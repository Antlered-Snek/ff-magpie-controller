import json
import math
import random
import threading
import time
from http.server import SimpleHTTPRequestHandler, HTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse


WEB_DIR = Path(__file__).resolve().parent
MAX_DURATION_MS = 600000
ODOMETRY_SAMPLE_FREQUENCY_HZ = 50.0
SENSOR_SAMPLE_CAPACITY = 512
PID_SAMPLE_CAPACITY = 256


class SITL(SimpleHTTPRequestHandler):
	"""In-memory simulation of the controller web API."""

	def __init__(self, *args, **kwargs):
		super().__init__(*args, directory=str(WEB_DIR), **kwargs)

	state_lock = threading.Lock()
	pid = {
		"linear": {"kp": 1.0, "ki": 0.1, "kd": 0.05, "kvf": 0.8, "ksf": 0.2},
		"angular": {"kp": 1.2, "ki": 0.08, "kd": 0.04, "kvf": 0.7, "ksf": 0.15},
		"yaw": {"kp": 0.9, "ki": 0.06, "kd": 0.03},
	}
	cutoffs = {"encoder": 10.0, "gyrometer": 8.0}
	servo_positions = {"storage_us": 1500, "deployment_us": 1500}
	grabber = {"servo": False, "magnet": False}
	command_state = {"kind": None, "started": 0.0, "duration": 0}
	linear_velocity = 0.0
	angular_velocity = 0.0
	sensor_captures = {}
	pid_capture = None

	def do_GET(self):
		parsed = urlparse(self.path)
		path = parsed.path
		if path == "/":
			self.path = "/webpage.html"
			super().do_GET()
		elif path == "/index.html":
			self.path = "/webpage.html"
			super().do_GET()
		elif path == "/api/status":
			self._action_telemetry()
		elif path == "/api/tuning/status":
			self._send_json({**self.pid, "cutoffs": dict(self.cutoffs)})
		elif path == "/api/tuning/cutoff/status":
			target = parse_qs(parsed.query).get("target", [""])[0]
			if target not in ("encoder", "gyrometer"):
				self._send_error("Target must be encoder or gyrometer.")
				return
			self._send_json({"target": target, "cutoff_hz": self.cutoffs[target]})
		elif path == "/api/tuning/servo/status":
			self._send_json(dict(self.servo_positions))
		elif path == "/api/tuning/samples":
			target = parse_qs(parsed.query).get("target", [""])[0]
			self._action_sensor_samples(target)
		elif path == "/api/tuning/pid-samples":
			self._action_pid_samples()
		else:
			super().do_GET()

	def do_POST(self):
		parsed = urlparse(self.path)
		path = parsed.path
		args = {key: values[-1] for key, values in parse_qs(parsed.query).items()}
		length = int(self.headers.get("Content-Length", "0"))
		content_type = self.headers.get("Content-Type", "")
		if length:
			body = self.rfile.read(length).decode("utf-8")
			if "application/json" in content_type:
				try:
					json_args = json.loads(body)
					if isinstance(json_args, dict):
						args.update({str(key): str(value) for key, value in json_args.items()})
				except json.JSONDecodeError:
					self._send_error("Invalid JSON.")
					return
			else:
				args.update({key: values[-1] for key, values in parse_qs(body).items()})

		if		path == "/api/velocity/linear":		self._action_velocity(args, True)
		elif	path == "/api/velocity/angular":	self._action_velocity(args, False)
		elif	path == "/api/pwm":					self._action_pwm(args)

		elif	path == "/api/tuning/gyro":			self._send_json({"message": "Gyrometer calibration complete."})
		elif	path == "/api/tuning/cutoff":		self._action_filter_cutoff(args)
		elif	path == "/api/tuning/servo":		self._action_servo_positions(args)
		elif	path == "/api/grabber":				self._action_grabber(args)
		elif	path == "/api/tuning/samples/start":			self._action_start_sensor_capture(args)
		elif	path in ("/api/tuning", "/api/tuning/save"):	self._action_tuning(args, path.endswith("/save"))
		else:	self.send_error(404)

	def _send_json(self, data, status=200):
		payload = json.dumps(data).encode("utf-8")
		self.send_response(status)
		self.send_header("Content-Type", "application/json")
		self.send_header("Content-Length", str(len(payload)))
		self.end_headers()
		self.wfile.write(payload)

	def _send_error(self, text, status=400):
		self._send_json({"error": text}, status)

	@staticmethod
	def _finite_float(value):
		try:
			number = float(value)
			return number if math.isfinite(number) else None
		except (TypeError, ValueError):
			return None

	@staticmethod
	def _unsigned(value, maximum):
		try:
			number = int(value)
			return number if 0 <= number <= maximum else None
		except (TypeError, ValueError):
			return None

	@staticmethod
	def _noise(scale):
		return random.gauss(0.0, scale)

	def _active_command(self):
		with self.state_lock:
			state = type(self)
			if state.command_state["kind"] is not None:
				elapsed = (time.monotonic() - state.command_state["started"]) * 1000.0
				if elapsed >= state.command_state["duration"]:
					state.command_state["kind"] = None
					state.command_state["duration"] = 0
					state.linear_velocity = 0.0
					state.angular_velocity = 0.0
			return state.command_state["kind"], state.command_state["started"], state.command_state["duration"]

	def _action_telemetry(self):
		kind, started, duration = self._active_command()
		state = type(self)
		if kind == "linear":
			linear = state.linear_velocity + self._noise(0.035)
			angular = self._noise(0.4)
		elif kind == "angular":
			linear = self._noise(0.035)
			angular = state.angular_velocity + self._noise(0.4)
		elif kind == "pwm":
			linear = self._noise(0.08)
			angular = self._noise(1.0)
		else:
			linear = self._noise(0.015)
			angular = self._noise(0.2)

		base_voltage = 7.4
		battery = base_voltage + self._noise(0.04)
		cell1 = battery * 0.5 + self._noise(0.015)
		cell2 = battery - cell1 + self._noise(0.015)
		self._send_json({
			"linear_velocity": round(linear, 7),
			"angular_velocity": round(angular, 7),
			"servo_state": self.grabber["servo"],
			"magnet_state": self.grabber["magnet"],
			"battery_voltage": round(battery, 2),
			"cell1": round(cell1, 2),
			"cell2": round(cell2, 2),
		})

	def _start_timed_command(self, kind, duration, linear=0.0, angular=0.0):
		with self.state_lock:
			state = type(self)
			state.command_state = {"kind": kind, "started": time.monotonic(), "duration": duration}
			state.linear_velocity = linear
			state.angular_velocity = angular

	def _action_velocity(self, args, is_linear):
		value = self._finite_float(args.get("value"))
		duration = self._unsigned(args.get("duration_ms"), MAX_DURATION_MS)
		if value is None or duration is None or duration == 0:
			self._send_error("Enter a finite velocity and duration (1-600000 ms).")
			return
		if is_linear:
			self._start_timed_command("linear", duration, linear=value)
		else:
			self._start_timed_command("angular", duration, angular=value)
		target = "linear" if is_linear else "angular"
		self._start_pid_capture(target, value, duration)
		self._send_json({"message": "Velocity accepted; timer started.", "remaining_ms": duration})

	def _action_pwm(self, args):
		pwm = self._unsigned(args.get("pwm"), 1023)
		duration = self._unsigned(args.get("duration_ms"), MAX_DURATION_MS)
		left = args.get("left_direction")
		right = args.get("right_direction")
		if (pwm is None or duration is None or duration == 0 or
			left not in ("1", "-1") or right not in ("1", "-1")):
			self._send_error("PWM must be 0-1023, directions -1/1, and duration 1-600000 ms.")
			return
		self._start_timed_command("pwm", duration)
		self._start_pid_capture("yaw", 0.0, duration)
		self._send_json({"message": "PWM accepted; timer started.", "remaining_ms": duration})

	def _start_pid_capture(self, target, desired, duration):
		with self.state_lock:
			type(self).pid_capture = {
				"state": "capturing",
				"target": target,
				"desired_value": desired,
				"sample_frequency_hz": 100.0,
				"started": time.monotonic(),
				"duration_ms": duration,
				"sample_count": 0,
			}

	def _action_tuning(self, args, save):
		mode = args.get("mode")
		kp = self._finite_float(args.get("kp"))
		ki = self._finite_float(args.get("ki"))
		kd = self._finite_float(args.get("kd"))
		if mode not in ("linear", "angular", "yaw") or kp is None or ki is None or kd is None:
			self._send_error("Enter finite PID constants")
			return
		constants = {"kp": kp, "ki": ki, "kd": kd}
		if mode in ("linear", "angular"):
			kvf = self._finite_float(args.get("kvf"))
			ksf = self._finite_float(args.get("ksf"))
			if kvf is None or ksf is None:
				self._send_error("Enter finite PID constants")
				return
			constants.update({"kvf": kvf, "ksf": ksf})
		with self.state_lock:
			self.pid[mode] = constants
		target = "yaw correction" if mode == "yaw" else mode
		suffix = "saved to Preferences" if save else "updated"
		self._send_json({"message": "{} PID constants {}.".format(target, suffix)})

	def _action_filter_cutoff(self, args):
		target = args.get("target")
		cutoff = self._finite_float(args.get("cutoff_hz"))
		if target not in ("encoder", "gyrometer"):
			self._send_error("Target must be encoder or gyrometer.")
			return
		if cutoff is None or cutoff <= 0.0 or cutoff >= ODOMETRY_SAMPLE_FREQUENCY_HZ / 2.0:
			self._send_error("Cutoff must be greater than 0 and below the 25 Hz Nyquist limit.")
			return
		with self.state_lock:
			self.cutoffs[target] = cutoff
		self._send_json({"message": "Cutoff update queued for odometry."})

	def _action_servo_positions(self, args):
		storage = self._unsigned(args.get("storage_us"), 2500)
		deployment = self._unsigned(args.get("deployment_us"), 2500)
		if storage is None or deployment is None or storage < 500 or deployment < 500:
			self._send_error("Servo positions must be between 500 and 2500 microseconds.")
			return
		with self.state_lock:
			self.servo_positions = {"storage_us": storage, "deployment_us": deployment}
		self._send_json({"message": "Servo positions updated and saved to Preferences."})

	def _action_grabber(self, args):
		servo = args.get("servo")
		magnet = args.get("magnet")
		if servo is None and magnet is None:
			self._send_error("Provide a servo or magnet state.")
			return

		def read_state(value):
			if value is None:
				return None
			if str(value).lower() in ("1", "true"):
				return True
			if str(value).lower() in ("0", "false"):
				return False
			return "invalid"

		servo_state = read_state(servo)
		magnet_state = read_state(magnet)
		if servo_state == "invalid":
			self._send_error("Servo must be true or false.")
			return
		if magnet_state == "invalid":
			self._send_error("Magnet must be true or false.")
			return
		with self.state_lock:
			if servo_state is not None:
				self.grabber["servo"] = servo_state
			if magnet_state is not None:
				self.grabber["magnet"] = magnet_state
			response = dict(self.grabber)
		self._send_json({"servo_state": response["servo"], "magnet_state": response["magnet"]})

	def _action_start_sensor_capture(self, args):
		target = args.get("target")
		if target not in ("encoder", "gyrometer"):
			self._send_error("Target must be encoder or gyrometer.")
			return
		with self.state_lock:
			existing = self.sensor_captures.get(target)
			if existing and existing["state"] == "capturing":
				self._send_json({"error": "A sample capture is already in progress."}, 409)
				return
			self.sensor_captures[target] = {
				"state": "capturing",
				"started": time.monotonic(),
				"sample_count": 0,
			}
		self._send_json({
			"state": "capturing",
			"target": target,
			"sample_capacity": SENSOR_SAMPLE_CAPACITY,
			"sample_frequency_hz": ODOMETRY_SAMPLE_FREQUENCY_HZ,
		}, 202)

	def _action_sensor_samples(self, target):
		if target not in ("encoder", "gyrometer"):
			self._send_error("Target must be encoder or gyrometer.")
			return
		with self.state_lock:
			capture = self.sensor_captures.get(target)
			if capture is None:
				self._send_json({"error": "No sample capture is available for this target."}, 409)
				return
			elapsed = time.monotonic() - capture["started"]
			if elapsed < 1.5:
				count = min(SENSOR_SAMPLE_CAPACITY, int(elapsed * ODOMETRY_SAMPLE_FREQUENCY_HZ))
				capture["sample_count"] = count
				self._send_json({
					"state": "capturing",
					"sample_count": count,
					"sample_capacity": SENSOR_SAMPLE_CAPACITY,
					"sample_frequency_hz": ODOMETRY_SAMPLE_FREQUENCY_HZ,
				})
				return
			capture["state"] = "complete"
			samples = self._sensor_samples(target)
			del self.sensor_captures[target]
		self._send_json({
			"state": "complete",
			"target": target,
			"sample_frequency_hz": ODOMETRY_SAMPLE_FREQUENCY_HZ,
			"sample_count": len(samples),
			"samples": samples,
		})

	def _sensor_samples(self, target):
		samples = []
		for index in range(SENSOR_SAMPLE_CAPACITY):
			phase = index / ODOMETRY_SAMPLE_FREQUENCY_HZ
			if target == "encoder":
				value = 0.45 * math.sin(2 * math.pi * 3.0 * phase) + self._noise(0.08)
			else:
				value = 6.0 * math.sin(2 * math.pi * 1.5 * phase) + self._noise(0.25)
			samples.append(round(value, 9))
		return samples

	def _action_pid_samples(self):
		with self.state_lock:
			capture = type(self).pid_capture
			if capture is None:
				self._send_json({"error": "No PID sample capture is available."}, 409)
				return
			elapsed = time.monotonic() - capture["started"]
			sample_rate = capture["sample_frequency_hz"]
			max_duration = min(
				capture["duration_ms"] / 1000.0,
				PID_SAMPLE_CAPACITY / sample_rate,
			)
			captured_duration = min(elapsed, max_duration)
			count = min(PID_SAMPLE_CAPACITY, int(captured_duration * sample_rate))
			complete = elapsed >= max_duration
			if not complete:
				capture["sample_count"] = count
				self._send_json({
					"state": "capturing",
					"target": "yaw correction" if capture["target"] == "yaw" else capture["target"],
					"sample_count": count,
					"sample_capacity": PID_SAMPLE_CAPACITY,
					"sample_frequency_hz": sample_rate,
				})
				return
			target = capture["target"]
			desired = capture["desired_value"]
			count = max(1, count)
			samples = self._pid_samples(target, desired, count)
		self._send_json({
			"state": "complete",
			"target": "yaw correction" if target == "yaw" else target,
			"desired_value": desired,
			"sample_frequency_hz": sample_rate,
			"sample_count": len(samples),
			"samples": samples,
		})

	def _pid_samples(self, target, desired, count):
		samples = []
		for index in range(count):
			phase = index / 100.0
			approach = 1.0 - math.exp(-phase * 2.5)
			noise = self._noise(0.03 if target == "linear" else 0.8)
			samples.append(round(desired * approach + noise, 9))
		return samples

def main() -> None:
	print("SITL running at http://localhost:8000")
	HTTPServer(("localhost", 8000), SITL).serve_forever()


if __name__ == "__main__":
	main()

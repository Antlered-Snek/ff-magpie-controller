#include "web_interface.h"
#include "grabber.h"

#include <cmath>
#include <cstdlib>




WebServer server(80);




bool parseDoubleValue(const char *input, double &value) {
	char *end;
	value = strtod(input, &end);
	return end != input && *end == '\0' && std::isfinite(value);
}

bool readDouble(const char *key, double &value) {
	return server.hasArg(key) &&
		   parseDoubleValue(server.arg(key).c_str(), value);
}

bool readUnsigned(const char *key, uint32_t maxValue, uint32_t &value) {
	if (!server.hasArg(key)) { return false; }
	String input = server.arg(key);
	if (input.isEmpty() || input[0] == '-') { return false; }
	char *end;
	unsigned long parsed = strtoul(input.c_str(), &end, 10);
	if (end == input.c_str() || *end || parsed > maxValue) { return false; }
	value = parsed;
	return true;
}

bool readSensorTarget(DSPTarget &target, const char *&targetName) {
	const String targetArg = server.arg("target");
	if (targetArg == "encoder") {
		target = DSPTarget::Encoder;
		targetName = "encoder";
		return true;
	}
	if (targetArg == "gyrometer") {
		target = DSPTarget::Gyrometer;
		targetName = "gyrometer";
		return true;
	}
	return false;
}

bool readPidUpdate(PID_Constants &constants, PID_Update &update) {
	
	// if (!server.hasArg("mode") || !server.hasArg("kp") ||
	// 	!server.hasArg("ki")) {
	// 	return false;
	// }

	// Check if updated constants are valid
	String mode = server.arg("mode");
	const bool failed_to_read_pid =
		!readDouble("kp", update.kp) ||
		!readDouble("ki", update.ki) ||
		!readDouble("kd", update.kd);
	if (failed_to_read_pid) { return false; }
	
	// Getting PID Constants
	if (mode == "linear") {
		if (!readDouble("kvf", update.kvf) || !readDouble("ksf", update.ksf)) { return false; }
		update.target = PID_ControlTarget::Linear;
		constants.linear.kp  = update.kp;
		constants.linear.ki  = update.ki;
		constants.linear.kd	 = update.kd;
		constants.linear.kvf = update.kvf;
		constants.linear.ksf = update.ksf;
		return true;
	}
	if (mode == "angular") {
		if (!readDouble("kvf", update.kvf) || !readDouble("ksf", update.ksf)) { return false; }
		update.target = PID_ControlTarget::Angular;
		constants.angular.kp  = update.kp;
		constants.angular.ki  = update.ki;
		constants.angular.kd  = update.kd;
		constants.angular.kvf = update.kvf;
		constants.angular.ksf = update.ksf;
		return true;
	}
	if (mode == "yaw") {
		update.target = PID_ControlTarget::Yaw;
		constants.yaw.kp = update.kp;
		constants.yaw.ki = update.ki;
		constants.yaw.kd = update.kd;
		return true;
	}
	return false;
}

uint32_t remaining(uint32_t started, uint32_t duration) {
	uint32_t elapsed = millis() - started;
	return elapsed >= duration ? 0 : duration - elapsed;
}

void sendError(const char *text) {
	server.send(400, "application/json", String("{\"error\":\"") + text + "\"}");
}











// Actions
void action_velocity(bool is_linear) {
	double value;
	uint32_t duration;
	if (!server.hasArg("value") || !readDouble("value", value) ||
		!readUnsigned("duration_ms", MAX_DURATION_MS, duration) ||
		duration == 0) {
		sendError("Enter a finite velocity and duration (1-600000 ms).");
		return;
	}
	const PID_ControlTarget captureTarget = is_linear
		? PID_ControlTarget::Linear
		: PID_ControlTarget::Angular;
	const double desiredValue = is_linear ? value : value * DEG_TO_RAD;
	if (is_linear) {
		pilot_state.move.linear = value;
		pilot_state.move.angular = 0.0;
		pilot_state.timedCommand = TimedCommandType::LinearVelocity;
	} else {
		pilot_state.move.linear = 0.0;
		pilot_state.move.angular = value*DEG_TO_RAD;
		pilot_state.timedCommand = TimedCommandType::AngularVelocity;
	}
	pilot_state.timer.started = millis();
	pilot_state.timer.duration = duration;

	// Send to Queue and Message
	BaseType_t queueResult = xQueueOverwrite(desired_twist, &pilot_state.move);
	if (queueResult != pdPASS) {
		pilot_state.timer.duration = 0;
		pilot_state.timedCommand = TimedCommandType::None;
		finish_pid_capture();
		server.send(500, "application/json",
					"{\"error\":\"Velocity command could not be sent to the controller.\"}");
		return;
	}
	if (!start_pid_capture(captureTarget, desiredValue, duration)) {
		pilot_state.move.linear = 0.0;
		pilot_state.move.angular = 0.0;
		pilot_state.timer.duration = 0;
		pilot_state.timedCommand = TimedCommandType::None;
		finish_pid_capture();
		xQueueOverwrite(desired_twist, &pilot_state.move);
		server.send(503, "application/json",
					"{\"error\":\"PID sampling was unavailable; velocity command stopped.\"}");
		return;
	}
	// Debug only: report accepted web velocity and queue result.
	Serial.printf(
		"DEBUG Web velocity: linear=%.3f angular=%.3f target_twist=%s\n",
		static_cast<double>(pilot_state.move.linear),
		static_cast<double>(pilot_state.move.angular),
		queueResult == pdPASS ? "OK" : "FAILED");
	server.send(200, "application/json",
				String("{\"message\":\"Velocity accepted; timer started.\",\"remaining_ms\":") +
					duration + "}");
}

void action_pwm() {
	uint32_t pwm, duration;
	int8_t leftDirection, rightDirection;
	const String leftDirectionArg = server.arg("left_direction");
	const String rightDirectionArg = server.arg("right_direction");
	if (!readUnsigned("pwm", 1023, pwm) ||
		(leftDirectionArg != "1" && leftDirectionArg != "-1") ||
		(rightDirectionArg != "1" && rightDirectionArg != "-1") ||
		!readUnsigned("duration_ms", MAX_DURATION_MS, duration) ||
		duration == 0) {
		sendError("PWM must be 0-1023, directions -1/1, and duration 1-600000 ms.");
		return;
	}
	leftDirection = static_cast<int8_t>(leftDirectionArg.toInt());
	rightDirection = static_cast<int8_t>(rightDirectionArg.toInt());
	pilot_state.move.linear = 0.0;
	pilot_state.move.angular = 0.0;
	xQueueOverwrite(desired_twist, &pilot_state.move);
	pilot_state.drive.direction.left = leftDirection;
	pilot_state.drive.direction.right = rightDirection;
	pilot_state.timer.started = millis();
	pilot_state.timer.duration = duration;
	pilot_state.timedCommand = TimedCommandType::Pwm;

	// Process to safe PWM
	pilot_state.drive.pwm = static_cast<uint16_t>(pwm);

	// Send to Queue and Message
	BaseType_t queueResult = xQueueOverwrite(pwm_request, &pilot_state.drive);
	if (queueResult != pdPASS) {
		pilot_state.timer.duration = 0;
		pilot_state.timedCommand = TimedCommandType::None;
		finish_pid_capture();
		server.send(500, "application/json",
					"{\"error\":\"PWM request could not be sent to the controller.\"}");
		return;
	}
	if (!start_pid_capture(PID_ControlTarget::Yaw, 0.0, duration)) {
		pilot_state.drive.pwm = 0;
		pilot_state.drive.direction.left = 0;
		pilot_state.drive.direction.right = 0;
		pilot_state.timer.duration = 0;
		pilot_state.timedCommand = TimedCommandType::None;
		finish_pid_capture();
		xQueueOverwrite(pwm_request, &pilot_state.drive);
		server.send(503, "application/json",
					"{\"error\":\"PID sampling was unavailable; PWM command stopped.\"}");
		return;
	}
	
	// Debug only: report accepted web PWM values and queue result.
	Serial.printf(
		"DEBUG Web PWM: shared=%u left_dir=%d right_dir=%d pwm_request=%s\n",
		static_cast<unsigned>(pilot_state.drive.pwm),
		static_cast<int>(pilot_state.drive.direction.left),
		static_cast<int>(pilot_state.drive.direction.right),
		queueResult == pdPASS ? "OK" : "FAILED");
	server.send(200, "application/json",
				String("{\"message\":\"PWM accepted; timer started.\",\"remaining_ms\":") +
					duration + "}");
}

void action_tuning(bool save) {
	PID_Constants constants = pilot_state.pid_constants;
	PID_Update update{};
	if (!readPidUpdate(constants, update)) {
		sendError("Enter finite PID constants");
		return;
	}
	pilot_state.pid_constants = constants;

	if (save) {	store_pid_constants(update.kp, update.ki, update.kd, update.target, update.kvf, update.ksf); }
	BaseType_t queueResult = xQueueOverwrite(pid_update, &update);

	// Determine Target PID Loop
	const char *target;
	if		(update.target == PID_ControlTarget::Linear)	{ target = "linear"; }
	else if (update.target == PID_ControlTarget::Angular)	{ target = "angular"; }
	else													{ target = "yaw correction"; }

	Serial.printf(save ? "DEBUG Saved %s PID: kp=%.5g ki=%.5g kd=%.5g kvf=%.5g ksf=%.5g queue=%s\n"
					   : "DEBUG Web %s PID: kp=%.5g ki=%.5g kd=%.5g kvf=%.5g ksf=%.5g queue=%s\n",
				 target, update.kp, update.ki, update.kd, update.kvf, update.ksf,
				 queueResult == pdPASS ? "OK" : "FAILED");
	if (queueResult != pdPASS) {
		server.send(500, "application/json",
					save
						? "{\"error\":\"PID constants were saved, but the live queue update failed.\"}"
						: "{\"error\":\"PID values were updated locally, but the queue update failed.\"}");
		return;
	}
	char response[160];
	snprintf(response, sizeof(response), "{\"message\":\"%s PID constants %s.\"}",
			 target, save ? "saved to Preferences" : "updated");
	server.send(200, "application/json", response);
}

void action_gyro_calibration() {
	calibrate_gyro_z();
	server.send(200, "application/json",
				"{\"message\":\"Gyrometer calibration complete.\"}");
}

void action_filter_cutoff() {
	const String targetArg = server.arg("target");
	double cutoffFrequency;
	DSPTarget target;
	if (targetArg == "encoder") {
		target = DSPTarget::Encoder;
	} else if (targetArg == "gyrometer") {
		target = DSPTarget::Gyrometer;
	} else {
		sendError("Target must be encoder or gyrometer.");
		return;
	}

	if (!readDouble("cutoff_hz", cutoffFrequency) ||
		cutoffFrequency <= 0.0 ||
		cutoffFrequency >= ODOMETRY_SAMPLE_FREQUENCY_HZ / 2.0) {
		sendError("Cutoff must be greater than 0 and below the 25 Hz Nyquist limit.");
		return;
	}
	if (cutoff_update == nullptr) {
		server.send(503, "application/json",
					"{\"error\":\"Cutoff update queue is unavailable.\"}");
		return;
	}

	Cutoff_Update update{};
	update.cutoff_freq_hz = cutoffFrequency;
	update.target = target;
	if (xQueueOverwrite(cutoff_update, &update) != pdPASS) {
		server.send(500, "application/json",
					"{\"error\":\"Cutoff update could not be queued.\"}");
		return;
	}
	server.send(200, "application/json",
				"{\"message\":\"Cutoff update queued for odometry.\"}");
}

void action_filter_cutoff_status() {
	DSPTarget target;
	const char *targetName;
	if (!readSensorTarget(target, targetName)) {
		sendError("Target must be encoder or gyrometer.");
		return;
	}

	double cutoffFrequency = get_cutoff_frequency(target);
	if (cutoffFrequency <= 0.0) {
		const double alpha = target == DSPTarget::Encoder
			? wheel_speed_filter_alpha
			: gyro_z_filter_alpha;
		const double cosine = (2.0 - alpha * alpha - 2.0 * alpha) /
							  (2.0 * (1.0 - alpha));
		if (std::isfinite(cosine) && alpha > 0.0 && alpha < 1.0) {
			const double clampedCosine = cosine < -1.0 ? -1.0 : (cosine > 1.0 ? 1.0 : cosine);
			cutoffFrequency = std::acos(clampedCosine) *
							  ODOMETRY_SAMPLE_FREQUENCY_HZ / (2.0 * PI);
		}
	}

	char json[96];
	snprintf(json, sizeof(json),
			 "{\"target\":\"%s\",\"cutoff_hz\":%.9g}",
			 targetName, static_cast<double>(cutoffFrequency));
	server.send(200, "application/json", json);
}

void action_servo_positions() {

	// Getting Value
	uint32_t storage, deployment;
	if (!readUnsigned("storage_us", SERVO_LIMIT.MAX_us, storage) ||
		!readUnsigned("deployment_us", SERVO_LIMIT.MAX_us, deployment) ||
		storage < SERVO_LIMIT.MIN_us ||
		deployment < SERVO_LIMIT.MIN_us) {
		sendError("Servo positions must be between 500 and 2500 microseconds.");
		return;
	}

	// Error check if queue exists
	if (servo_update == nullptr) {
		server.send(503, "application/json",
					"{\"error\":\"Servo position update queue is unavailable.\"}");
		return;
	}

	Servo_Positions positions{
		static_cast<uint16_t>(storage),
		static_cast<uint16_t>(deployment)
	};
	store_servo_positions(positions);
	if (xQueueOverwrite(servo_update, &positions) != pdPASS) {
		server.send(500, "application/json",
					"{\"error\":\"Servo positions were saved, but the live update could not be queued.\"}");
		return;
	}
	server.send(200, "application/json",
				"{\"message\":\"Servo positions updated and saved to Preferences.\"}");
}

void action_servo_position_status() {
	Servo_Positions positions{};
	if (!read_servo_positions(positions)) {
		server.send(503, "application/json",
					"{\"error\":\"Servo position Preferences are unavailable.\"}");
		return;
	}
	char json[96];
	snprintf(json, sizeof(json),
			 "{\"storage_us\":%u,\"deployment_us\":%u}",
			 static_cast<unsigned>(positions.storage_us),
			 static_cast<unsigned>(positions.deployment_us));
	server.send(200, "application/json", json);
}

void action_sensor_samples() {
	DSPTarget target;
	const char *targetName;
	if (!readSensorTarget(target, targetName)) {
		sendError("Target must be encoder or gyrometer.");
		return;
	}

	FFT_Samples samples{};
	const SensorCaptureStatus status = get_sensor_capture(target, samples);
	if (status == SensorCaptureStatus::Unavailable) {
		server.send(503, "application/json",
					"{\"error\":\"Sample capture state is unavailable.\"}");
		return;
	}
	if (status == SensorCaptureStatus::Idle) {
		server.send(409, "application/json",
					"{\"error\":\"No sample capture is available for this target.\"}");
		return;
	}

	if (status == SensorCaptureStatus::Capturing) {
		char json[160];
		snprintf(json, sizeof(json),
				 "{\"state\":\"capturing\",\"sample_count\":%u,\"sample_capacity\":%u,"
				 "\"sample_frequency_hz\":%.1f}",
				 static_cast<unsigned>(samples.sample_count),
				 static_cast<unsigned>(SENSOR_SAMPLE_CAPACITY),
				 ODOMETRY_SAMPLE_FREQUENCY_HZ);
		server.send(200, "application/json", json);
		return;
	}

	String json;
	json.reserve(12000);
	json = "{\"state\":\"complete\",\"target\":\"";
	json += targetName;
	json += "\",\"sample_frequency_hz\":";
	json += String(samples.sample_frequency_hz, 3);
	json += ",\"sample_count\":";
	json += String(samples.sample_count);
	json += ",\"samples\":[";
	for (uint16_t i = 0; i < samples.sample_count; ++i) {
		if (i > 0) { json += ','; }
		char sample[24];
		snprintf(sample, sizeof(sample), "%.9g", samples.samples[i]);
		json += sample;
	}
	json += "]}";
	server.send(200, "application/json", json);
	clear_sensor_capture(target);
}

void action_start_sensor_capture() {
	DSPTarget target;
	const char *targetName;
	if (!readSensorTarget(target, targetName)) {
		sendError("Target must be encoder or gyrometer.");
		return;
	}
	const SensorCaptureStartResult result = start_sensor_capture(target);
	if (result == SensorCaptureStartResult::Busy) {
		server.send(409, "application/json",
					"{\"error\":\"A sample capture is already in progress.\"}");
		return;
	}
	if (result == SensorCaptureStartResult::Unavailable) {
		server.send(503, "application/json",
					"{\"error\":\"Sample capture could not be started.\"}");
		return;
	}
	char json[128];
	snprintf(json, sizeof(json),
			 "{\"state\":\"capturing\",\"target\":\"%s\",\"sample_capacity\":%u,"
			 "\"sample_frequency_hz\":%.1f}",
			 targetName,
			 static_cast<unsigned>(SENSOR_SAMPLE_CAPACITY),
			 ODOMETRY_SAMPLE_FREQUENCY_HZ);
	server.send(202, "application/json", json);
}

void action_pid_samples() {
	PID_Capture capture{};
	const PIDCaptureStatus status = get_pid_capture(capture);
	if (status == PIDCaptureStatus::Unavailable) {
		server.send(503, "application/json",
					"{\"error\":\"PID sample capture is unavailable.\"}");
		return;
	}
	if (status == PIDCaptureStatus::Idle) {
		server.send(409, "application/json",
					"{\"error\":\"No PID sample capture is available.\"}");
		return;
	}

	const char *targetName = capture.target == PID_ControlTarget::Linear
		? "linear"
		: capture.target == PID_ControlTarget::Angular ? "angular" : "yaw correction";
	if (status == PIDCaptureStatus::Capturing) {
		char json[192];
		snprintf(json, sizeof(json),
				 "{\"state\":\"capturing\",\"target\":\"%s\",\"sample_count\":%u,"
				 "\"sample_capacity\":%u,\"sample_frequency_hz\":%.1f}",
				 targetName,
				 static_cast<unsigned>(capture.sample_count),
				 static_cast<unsigned>(capture.sample_capacity),
				 capture.sample_frequency_hz);
		server.send(200, "application/json", json);
		return;
	}

	String json;
	json.reserve(6000);
	json = "{\"state\":\"complete\",\"target\":\"";
	json += targetName;
	json += "\",\"desired_value\":";
	json += String(capture.desired_value, 9);
	json += ",\"sample_frequency_hz\":";
	json += String(capture.sample_frequency_hz, 3);
	json += ",\"sample_count\":";
	json += String(capture.sample_count);
	json += ",\"samples\":[";
	for (uint16_t i = 0; i < capture.sample_count; ++i) {
		if (i > 0) { json += ','; }
		char sample[24];
		snprintf(sample, sizeof(sample), "%.9g", capture.samples[i]);
		json += sample;
	}
	json += "]}";
	server.send(200, "application/json", json);
}

void action_pid_status() {
	double encoderCutoff = get_cutoff_frequency(DSPTarget::Encoder);
	double gyrometerCutoff = get_cutoff_frequency(DSPTarget::Gyrometer);
	const auto cutoffFromAlpha = [](double alpha) {
		if (!std::isfinite(alpha) || alpha <= 0.0 || alpha >= 1.0) { return 0.0; }
		const double cosine = (2.0 - alpha * alpha - 2.0 * alpha) / (2.0 * (1.0 - alpha));
		if (!std::isfinite(cosine)) { return 0.0; }
		const double clampedCosine = cosine < -1.0 ? -1.0 : (cosine > 1.0 ? 1.0 : cosine);
		return std::acos(clampedCosine) * ODOMETRY_SAMPLE_FREQUENCY_HZ / (2.0 * PI);
	};
	if (encoderCutoff <= 0.0) { encoderCutoff = cutoffFromAlpha(wheel_speed_filter_alpha); }
	if (gyrometerCutoff <= 0.0) { gyrometerCutoff = cutoffFromAlpha(gyro_z_filter_alpha); }

	char json[768];
	snprintf(json, sizeof(json),
			 "{\"linear\":{\"kp\":%.17g,\"ki\":%.17g,\"kd\":%.17g,\"kvf\":%.17g,\"ksf\":%.17g},"
			 "\"angular\":{\"kp\":%.17g,\"ki\":%.17g,\"kd\":%.17g,\"kvf\":%.17g,\"ksf\":%.17g},"
			 "\"yaw\":{\"kp\":%.17g,\"ki\":%.17g,\"kd\":%.17g},"
			 "\"cutoffs\":{\"encoder\":%.9g,\"gyrometer\":%.9g}}",
			 pilot_state.pid_constants.linear.kp,
			 pilot_state.pid_constants.linear.ki,
			 pilot_state.pid_constants.linear.kd,
			 pilot_state.pid_constants.linear.kvf,
			 pilot_state.pid_constants.linear.ksf,
			 pilot_state.pid_constants.angular.kp,
			 pilot_state.pid_constants.angular.ki,
			 pilot_state.pid_constants.angular.kd,
			 pilot_state.pid_constants.angular.kvf,
			 pilot_state.pid_constants.angular.ksf,
			 pilot_state.pid_constants.yaw.kp,
			 pilot_state.pid_constants.yaw.ki,
			 pilot_state.pid_constants.yaw.kd,
			 encoderCutoff,
			 gyrometerCutoff);
	server.send(200, "application/json", json);
}

void action_grabber() {
	Grabber requested = pilot_state.grabber;
	bool hasUpdate = false;
	const auto readState = [](const char *key, bool &state) {
		const String value = server.arg(key);
		if (value == "1" || value.equalsIgnoreCase("true")) { state = true; return true; }
		if (value == "0" || value.equalsIgnoreCase("false")) { state = false; return true; }
		return false;
	};
	if (server.hasArg("servo")) {
		if (!readState("servo", requested.servo)) {
			server.send(400, "application/json", "{\"error\":\"Servo must be true or false.\"}");
			return;
		}
		hasUpdate = true;
	}
	if (server.hasArg("magnet")) {
		if (!readState("magnet", requested.magnet)) {
			server.send(400, "application/json", "{\"error\":\"Magnet must be true or false.\"}");
			return;
		}
		hasUpdate = true;
	}
	if (!hasUpdate) {
		server.send(400, "application/json", "{\"error\":\"Provide a servo or magnet state.\"}");
		return;
	}
	if (grab == nullptr || xQueueOverwrite(grab, &requested) != pdPASS) {
		server.send(503, "application/json", "{\"error\":\"Grabber command could not be queued.\"}");
		return;
	}
	pilot_state.grabber = requested;
	Serial.printf("DEBUG Web grabber: servo=%s magnet=%s\n",
		requested.servo ? "DEPLOYED" : "STOWED",
		requested.magnet ? "ON" : "OFF");
	char json[64];
	snprintf(json, sizeof(json), "{\"servo_state\":%s,\"magnet_state\":%s}",
		requested.servo ? "true" : "false",
		requested.magnet ? "true" : "false");
	server.send(200, "application/json", json);
}

void action_telemetry() {
	float cell1Voltage = pilot_state.telemetry.battery.cell1_mv / 1000.0f;
	float cell2Voltage = pilot_state.telemetry.battery.cell2_mv / 1000.0f;
	float batteryVoltage = cell1Voltage + cell2Voltage;

	// Send JSON
	char json[192];
	snprintf(json, sizeof(json),
			 "{\"linear_velocity\":%.7g,\"angular_velocity\":%.7g,"
			 "\"servo_state\":%s,\"magnet_state\":%s,\"battery_voltage\":%.2f,"
			 "\"cell1\":%.2f,\"cell2\":%.2f}",
			 static_cast<double>(pilot_state.telemetry.move.linear),
			 static_cast<double>(pilot_state.telemetry.move.angular*RAD_TO_DEG),
			 pilot_state.telemetry.grabber.servo ? "true" : "false",
			 pilot_state.telemetry.grabber.magnet ? "true" : "false",
			 static_cast<double>(batteryVoltage),
			 static_cast<double>(cell1Voltage),
			 static_cast<double>(cell2Voltage));
	server.send(200, "application/json", json);
}










// handling
void beginWebInterface() {
	server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
	server.on("/api/status", 				HTTP_GET , [] { action_telemetry(); });
	server.on("/api/velocity/linear",		HTTP_POST, [] { action_velocity(true); });
	server.on("/api/velocity/angular",		HTTP_POST, [] { action_velocity(false); });
	server.on("/api/pwm",					HTTP_POST, [] { action_pwm(); });
	server.on("/api/tuning",				HTTP_POST, [] { action_tuning(false); });
	server.on("/api/tuning/save",			HTTP_POST, [] { action_tuning(true); });
	server.on("/api/tuning/status",			HTTP_GET,  [] { action_pid_status(); });
	server.on("/api/tuning/gyro",			HTTP_POST, [] { action_gyro_calibration(); });
	server.on("/api/tuning/cutoff",			HTTP_POST, [] { action_filter_cutoff(); });
	server.on("/api/tuning/cutoff/status",	HTTP_GET,  [] { action_filter_cutoff_status(); });
	server.on("/api/tuning/servo",			HTTP_POST, [] { action_servo_positions(); });
	server.on("/api/tuning/servo/status",	HTTP_GET,  [] { action_servo_position_status(); });
	server.on("/api/tuning/samples",		HTTP_GET,  [] { action_sensor_samples(); });
	server.on("/api/tuning/samples/start",	HTTP_POST, [] { action_start_sensor_capture(); });
	server.on("/api/tuning/pid-samples",	HTTP_GET,  [] { action_pid_samples(); });
	server.on("/api/grabber",				HTTP_POST, [] { action_grabber(); });
	server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
	server.begin();
}

void handleWebInterface() { server.handleClient(); }

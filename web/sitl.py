import json
from http.server import SimpleHTTPRequestHandler, HTTPServer


# state = {"led": False, "sensor": 42}

class SITL(SimpleHTTPRequestHandler):
	"""TODO:

- PID Tuning calls do not do anything

- Telemetry data, like velocities, batteries, and grabber are all simulated

- PID graphs and FFT are also simulated

- Most signals have random noise on them of different signals. Likely from a standardized "simulate noise" function

	"""
	
	def do_GET(self):
		# if self.path == "/api/status":
		# 	self._send_json(state)
		# else:
		# 	# Automatically serves index.html and static files in /web
		# 	super().do_GET()
		pass

	def do_POST(self):
		# if self.path == "/api/toggle":
		# 	state["led"] = not state["led"]
		# 	print(f"[SITL] LED toggled -> {state['led']}")
		# 	self._send_json(state)
		# else:
		# 	self.send_error(404)
		pass

	def _send_json(self, data):
		# self.send_response(200)
		# self.send_header("Content-Type", "application/json")
		# self.end_headers()
		# self.wfile.write(json.dumps(data).encode())
		pass

def main() -> None:
	print("SITL running at http://localhost:8000")
	HTTPServer(("localhost", 8000), SITL).serve_forever()


if __name__ == "__main__":
	main()

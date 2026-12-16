#include "pilot.h"
#include "web_interface.h"

#include "pins.h"
#include <cstring>


TaskHandle_t pilot_xHandle = NULL;


// Serial Input Variables
char serialBuffer[64];
size_t serialLength = 0;
bool serialOverflow = false;
PilotState pilot_state{};		// Object containing everything the Pilot did


// Task Functions
void pilot_task(void *parameter) {
	while (true) {
		// Receive Telemetry, etc every loop
		expire_timed_command();
		xQueueReceive(telemetry_data, &pilot_state.telemetry, 0);

		// Constants
		const bool is_manually_piloted = check_connection();
		const bool is_autonomous = true;
		
		// Mode of Operation
		if	(is_manually_piloted) {
			serialLength = 0;
			serialOverflow = false;
			while (Serial1.available()) { Serial1.read(); }
			handleWebInterface();
		}
		else if (is_autonomous) {
			read_serial_command();
			send_serial_telemetry();
		}

		// Speed Limit
		vTaskDelay(pdMS_TO_TICKS(10));
	}
}

void pilot_setup() {
	Serial.println("Pilot Task Setup:");
	Serial.println("     Desc: reading commands from Raspberry Pi or a human Pilot for movement and tuning\n");

	// Raspberry Pi Communication
	Serial1.begin(115200, SERIAL_8N1, SERIAL1_RX_PIN, SERIAL1_TX_PIN);
	Serial.println("> Raspberry Pi Serial initialized...");

	// Getting PID Constants for Webpage Display
	get_pid_constants(&pilot_state.pid_constants.linear.kp,  &pilot_state.pid_constants.linear.ki,  &pilot_state.pid_constants.linear.kd, PID_ControlTarget::Linear, &pilot_state.pid_constants.linear.kvf, &pilot_state.pid_constants.linear.ksf);
	get_pid_constants(&pilot_state.pid_constants.angular.kp, &pilot_state.pid_constants.angular.ki, &pilot_state.pid_constants.angular.kd, PID_ControlTarget::Angular, &pilot_state.pid_constants.angular.kvf, &pilot_state.pid_constants.angular.ksf);
	get_pid_constants(&pilot_state.pid_constants.yaw.kp, &pilot_state.pid_constants.yaw.ki, &pilot_state.pid_constants.yaw.kd, PID_ControlTarget::Yaw);
	pilot_state.drive.direction.left  = 0;
	pilot_state.drive.direction.right = 0;
	Serial.println("> Control constants acquired from memory...");

	// Access Point Setup
	WiFi.mode(WIFI_AP);
	const bool wifi_ap_successful = WiFi.softAP(AP_SSID, AP_PASSWORD);
	if (!wifi_ap_successful) {
		Serial.println("> Failed to start tuning access point!");
	}
	else {
		beginWebInterface();
		Serial.printf("> Tuning AP ready: %s at http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
		Serial.println("> Access Point initialized...");
	}

	// Task
	xTaskCreatePinnedToCore(
		pilot_task,
		"Pilot Task",
		8192,
		NULL,
		1,
		&pilot_xHandle,
		0
	);
	Serial.println("Pilot Task created!");
}






// Function Definitions
void apply_serial_command(char *line) {
	// Serial1 command format is "<linear>,<angular>,<servo>,<magnet>".
	// The grabber fields accept 0/1 or false/true.
	char *firstEnd;
	double linear = strtod(line, &firstEnd);
	if (firstEnd == line || *firstEnd != ',') { return; }

	char *second = firstEnd + 1;
	char *secondEnd;
	double angular = strtod(second, &secondEnd);
	if (secondEnd == second || *secondEnd != ',' || !std::isfinite(linear) ||
		!std::isfinite(angular)) {
		return;
	}

	char *servoValue = secondEnd + 1;
	char *magnetValue = strchr(servoValue, ',');
	if (magnetValue == nullptr) { return; }
	*magnetValue++ = '\0';
	const auto parseBoolean = [](char *value, bool &state) {
		while (*value == ' ' || *value == '\t') { ++value; }
		char *end = value + strlen(value);
		while (end > value && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) { --end; }
		*end = '\0';
		if (strcmp(value, "1") == 0 || strcasecmp(value, "true") == 0) { state = true; return true; }
		if (strcmp(value, "0") == 0 || strcasecmp(value, "false") == 0) { state = false; return true; }
		return false;
	};
	Grabber grabberState{};
	if (!parseBoolean(servoValue, grabberState.servo) ||
		!parseBoolean(magnetValue, grabberState.magnet) ||
		strchr(magnetValue, ',') != nullptr) {
		return;
	}

	finish_pid_capture();

	// Update Data
	pilot_state.move.linear		= linear;
	pilot_state.move.angular	= angular;
	pilot_state.grabber			= grabberState;
	BaseType_t twistQueueResult	= xQueueOverwrite(desired_twist, &pilot_state.move);
	BaseType_t grabQueueResult	= xQueueOverwrite(grab, &pilot_state.grabber);

	// Debug only: report accepted Serial1 values and whether both queues were updated.
	Serial.printf(
		"DEBUG Serial1 accepted: linear=%.3f angular=%.3f servo=%s magnet=%s "
		"target_twist=%s grab=%s\n",
		static_cast<double>(pilot_state.move.linear),
		static_cast<double>(pilot_state.move.angular),
		pilot_state.grabber.servo ? "DEPLOYED" : "STOWED",
		pilot_state.grabber.magnet ? "ON" : "OFF",
		twistQueueResult == pdPASS ? "OK" : "FAILED",
		grabQueueResult == pdPASS ? "OK" : "FAILED");

	pilot_state.timer.duration = 0;
	pilot_state.timedCommand = TimedCommandType::None;
}

void read_serial_command() {
	while (Serial1.available()) {
		char ch = static_cast<char>(Serial1.read());
		if (ch == '\n') {
			// Ignore an overlong line entirely rather than parsing a truncated
			// command; resume accepting input after its newline.
			if (!serialOverflow && serialLength > 0) {
				serialBuffer[serialLength] = '\0';
				apply_serial_command(serialBuffer);
			}
			serialLength = 0;
			serialOverflow = false;
		} else if (!serialOverflow) {
			const bool is_within_buffer_size = (serialLength + 1) < sizeof(serialBuffer);
			if	(is_within_buffer_size)	{ serialBuffer[serialLength++] = ch; }
			else						{ serialLength = 0; serialOverflow = true; }
		}
	}
}

void expire_timed_command() {
	// Unsigned subtraction keeps elapsed-time checks correct across millis()
	// rollover. Each command type stops only the target it controls.
	if (pilot_state.timedCommand == TimedCommandType::None ||
		static_cast<uint32_t>(millis() - pilot_state.timer.started) < pilot_state.timer.duration) {
		return;
	}

	finish_pid_capture();

	if		(pilot_state.timedCommand == TimedCommandType::LinearVelocity) {
		pilot_state.move.linear = 0;
		xQueueOverwrite(desired_twist, &pilot_state.move);

	}
	else if (pilot_state.timedCommand == TimedCommandType::AngularVelocity) {
		pilot_state.move.angular = 0;
		xQueueOverwrite(desired_twist, &pilot_state.move);
	}
	else if (pilot_state.timedCommand == TimedCommandType::Pwm) {
		// PWM is routed through the controller like every other motor request;
		// zero directions tell it to send an explicit stop to the driver.
		pilot_state.drive.pwm = 0;
		pilot_state.drive.direction.left  = 0;
		pilot_state.drive.direction.right = 0;
		xQueueOverwrite(pwm_request, &pilot_state.drive);
	}

	// Reset Timer
	pilot_state.timer.duration = 0;
	pilot_state.timedCommand = TimedCommandType::None;
}

void send_serial_telemetry() {
	const Telemetry_Data &telemetry = pilot_state.telemetry;
	// Output: <linear>,<angular>,<servo>,<magnet>,<cell1_mv>,<cell2_mv>,<distance>\n
	Serial1.printf("%.3f,%.3f,%u,%u,%u,%u,%u\n",
				   telemetry.move.linear,
				   telemetry.move.angular,
				   static_cast<unsigned>(telemetry.grabber.servo),
				   static_cast<unsigned>(telemetry.grabber.magnet),
				   static_cast<unsigned>(telemetry.battery.cell1_mv),
				   static_cast<unsigned>(telemetry.battery.cell2_mv),
				   static_cast<unsigned>(telemetry.rangefinder.distance));
}

bool check_connection() {
	static uint8_t previous_station_count = 0;
	uint8_t station_count = WiFi.softAPgetStationNum();
	
	// Dsiplay when Pilot connects
	const bool change_in_station_count = (station_count != previous_station_count);
	if (change_in_station_count) {
		if 		(station_count > previous_station_count) 	{ Serial.println("Pilot connected."); }
		else if (station_count < previous_station_count) 	{ Serial.println("Pilot disconnected."); }
		previous_station_count = station_count;
	}

	// Selects manual_piloting if any pilot is present
	return (station_count > 0);
}
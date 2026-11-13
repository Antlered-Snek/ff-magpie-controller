#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>

#include "queue_interfaces.h"
#include "controller.h"
#include <cstring>


// Wifi Credentials
const char AP_SSID[] 		= "Magpie-Tuning";
const char AP_PASSWORD[]	= "magpie1234";


// Structures
struct CommandTimer {
	uint32_t started = 0;
	uint32_t duration = 0;
};
enum class TimedCommandType : uint8_t {
	None,
	LinearVelocity,
	AngularVelocity,
	Pwm
};
struct PilotState {
	Twist move{};
	Grabber grabber{};
	Telemetry_Data telemetry{};
	Pwm_Request drive{};
	PID_Constants pid_constants{};
	Cross_Coupling_Update cross_couple_constant{};
	CommandTimer timer;
	TimedCommandType timedCommand = TimedCommandType::None;
};
extern PilotState pilot_state;




// Function Declarations
void apply_serial_command(char *line);
void read_serial_command();
void expire_timed_command();
void send_serial_telemetry();
bool check_connection();


// Task
void pilot_setup();
void pilot_task(void *parameter);
extern TaskHandle_t pilot_xHandle;

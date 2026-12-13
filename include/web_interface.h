#pragma once

#include <Arduino.h>
#include <WebServer.h>

#include "pilot.h"
#include "odometry.h"



constexpr uint32_t MAX_DURATION_MS = 600000;
extern WebServer server;
extern const char PAGE[];

// Function Definitions
bool parseDoubleValue(const char *input, double &value);
bool readDouble(const char *key, double &value);
bool readUnsigned(const char *key, uint32_t maxValue, uint32_t &value);
bool readPidUpdate(PID_Constants &constants, PID_Update &update);
uint32_t remaining(uint32_t started, uint32_t duration);
void sendError(const char *text);


// Actions
void action_telemetry();
void action_velocity(bool is_linear);
void action_pwm();
void action_tuning(bool save);
void action_gyro_calibration();
void action_filter_cutoff();
void action_filter_cutoff_status();
void action_servo_positions();
void action_servo_position_status();
void action_sensor_samples();
void action_start_sensor_capture();
void action_pid_samples();
void action_grabber();


// Handling
void beginWebInterface();
void handleWebInterface();

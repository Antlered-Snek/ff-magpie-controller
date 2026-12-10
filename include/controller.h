#pragma once

#include <Arduino.h>
#include "queue_interfaces.h"
#include <Preferences.h>
#include <PID_v2.h>


const double EPSILON = 0.0001;

// Global Variables
extern Rangefinder lidar;
extern Grabber arm;
extern Battery_Voltage battery;
extern const uint16_t motor_max_voltage_mv;

// PID Variables
extern Twist velocity_input;
extern Twist velocity_desired;
extern double pwm_output;

// Feedforward Constants (Custom)
extern Feedforward_Constants  linear_ff;
extern Feedforward_Constants angular_ff;


// PID Loops
extern PID pid_linear;
extern PID pid_angular;
extern PID pid_yaw;


// Task
void controller_setup();
void controller_task(void *parameter);
extern TaskHandle_t controller_xHandle;


// Function Declarations
	// Control Constants
void get_pid_constants(double *kp, double *ki, double *kd, PID_ControlTarget target, double *kvf = nullptr, double *ksf = nullptr);
void store_pid_constants(double kp, double ki, double kd, PID_ControlTarget target, double kvf = 0.0, double ksf = 0.0);
uint16_t clamp_motor_pwm(double value);
void update_pwm_request(Pwm_Request &request);

// Process Wrappers
void update_yaw_correction_pid(bool is_linear_motion, bool command_updated, bool gyro_sample_updated);
void compute_pid_and_update_motors(bool gyro_sample_updated);
void update_motors(bool is_turning, bool is_moving);
inline void emergency_stop_operation(uint8_t cell_number, uint16_t cell_voltage);



// Function Definitions
void emergency_stop_operation(uint8_t cell_number, uint16_t cell_voltage) {
	pwm_output = 0;
	update_motors(false, false);
	Serial.printf("Cell%d: has a value of %d, which is below safe levels", cell_number, cell_voltage);
}

#pragma once

#include <Arduino.h>
#include "queue_interfaces.h"
#include <Preferences.h>
#include <PID_v2.h>


// Global Variables
extern Rangefinder lidar;
extern Grabber arm;
extern Battery_Voltage battery;
extern int16_t pack_voltage_mv;
extern const uint16_t motor_max_voltage_mv;

// PID Variables
extern Twist velocity_input;
extern Twist velocity_desired;
extern double pwm_output;

// PID Loops
extern PID pid_linear;
extern PID pid_angular;


// Task
void controller_setup();
void controller_task(void *parameter);
extern TaskHandle_t controller_xHandle;


// Function Declarations
uint16_t convert_to_slow_decay(uint16_t original_10bit_pwm, uint16_t voltage_mv);
uint16_t convert_to_fast_decay(uint16_t original_10bit_pwm, uint16_t voltage_mv);
void get_pid_constants(double *kp, double *ki, PID_ControlTarget target);
void store_pid_constants(double kp, double ki, PID_ControlTarget target);

// Process Wrappers
void update_encoder_direction(Raw_Drive *sent);
void compute_pid_and_update_motors();
void update_motors(bool is_turning, bool is_moving);
inline void emergency_stop_operation(uint8_t cell_number, uint16_t cell_voltage);



// Function Definitions
void emergency_stop_operation(uint8_t cell_number, uint16_t cell_voltage) {
	pwm_output = 0;
	update_motors(false, false);
	Serial.printf("Cell%d: has a value of %d, which is below safe levels", cell_number, cell_voltage);
}
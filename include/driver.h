#pragma once

#include <Preferences.h>
#include "queue_interfaces.h"


// Variables
extern double cross_couple_k;


// Task
void driver_setup();
void driver_task(void *parameter);
extern TaskHandle_t driver_xHandle;

// Function Declarations
// void drive_motor_raw_slow_decay(Raw_Drive input);
void drive_motor_raw_fast_decay(uint16_t *left_pwm, uint16_t *right_pwm, Raw_Drive input);
void update_encoder_direction(const Raw_Drive *command);
double get_cross_couple_constant();
void store_cross_couple_constant(double k);
void calculate_cross_couple(uint16_t *left_pwm, uint16_t *right_pwm, Raw_Drive input);
inline uint16_t clamp_pwm(double value);


// Function Definitions
uint16_t clamp_pwm(double value) {
	if (value <= 0.0)		{ return 0; }
	if (value >= 1023.0)	{ return 1023; }
	return static_cast<uint16_t>(value);
};
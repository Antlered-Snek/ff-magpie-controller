#pragma once

#include <Arduino.h>
#include "queue_interfaces.h"
#include <Preferences.h>
#include <PID_v2.h>


// Control Variables
static const uint16_t motor_max_voltage_mv = 5400;		// Using Slow-Decay on DRV8833, so I wanna keep the voltage at very safe levels for now
extern int16_t pack_voltage_mv;
Preferences preferences;
	// PID
Twist velocity_input;
Twist velocity_desired;
double pwm_output;
PID pid_linear (&velocity_input.linear,  &pwm_output, &velocity_desired.linear , 1.0, 0.01, 0.0, DIRECT);
PID pid_angular(&velocity_input.angular, &pwm_output, &velocity_desired.angular, 1.0, 0.01, 0.0, DIRECT);


// Task
void controller_setup();
void controller_task(void *parameter);
extern TaskHandle_t controller_xHandle;


// Function Declarations
inline uint16_t convert_to_slow_decay(uint16_t original_10bit_pwm, uint16_t voltage_mv);



// Function Definitions
uint16_t convert_to_slow_decay(uint16_t original_10bit_pwm, uint16_t full_voltage_mv) {
	if (full_voltage_mv <= motor_max_voltage_mv) { return (1023 - original_10bit_pwm); }

	// PWM throttling for an overvoltaged motor
	uint16_t denominator	= full_voltage_mv;
	uint16_t numerator		= original_10bit_pwm * motor_max_voltage_mv;
	uint16_t new_10bit_pwm	= (numerator + denominator/2) / denominator;

	return (1023 - new_10bit_pwm);
}
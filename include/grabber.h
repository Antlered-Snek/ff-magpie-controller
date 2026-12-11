#pragma once

#include <ESP32Servo.h>
#include "queue_interfaces.h"


// Constants
constexpr struct {
	uint16_t MIN_us = 500;
	uint16_t MAX_us = 2500;
	uint16_t DEF_us = 1500;
} SERVO_LIMIT;

// Variables
extern Servo servo;
extern Servo_Positions servo_positions;


// Task
void grabber_setup();
void grabber_task(void *parameter);
extern TaskHandle_t grabber_xHandle;

// Function Declarations
bool servo_beyond_limits(const Servo_Positions &positions);
bool read_servo_positions(Servo_Positions &positions);
void store_servo_positions(const Servo_Positions &positions);

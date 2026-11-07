#pragma once

#include <ESP32Servo.h>
#include "queue_interfaces.h"


// Variables
extern Servo servo;
const int servo_position[] = {1500, 1500};	// {Storage, Deployment}


// Task
void grabber_setup();
void grabber_task(void *parameter);
extern TaskHandle_t grabber_xHandle;
#pragma once

#include <Arduino.h>
#include "queue_interfaces.h"



// Task
void driver_setup();
void driver_task(void *parameter);
extern TaskHandle_t driver_xHandle;

// Function Declarations
void drive_motor_raw(Raw_Drive input);

#pragma once

#include "queue_interfaces.h"



// Task
void driver_setup();
void driver_task(void *parameter);
extern TaskHandle_t driver_xHandle;

// Function Declarations
void drive_motor_raw_slow_decay(Raw_Drive input);
void drive_motor_raw_fast_decay(Raw_Drive input);
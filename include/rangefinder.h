#pragma once

#include <VL53L1X.h>
#include "queue_interfaces.h"


// Variables
extern VL53L1X tof;
const int16_t TOF_OFFSET = -70;

// Task
void rangefinder_setup();
void rangefinder_task(void *parameter);
extern TaskHandle_t rangefinder_xHandle;

// Function Declarations
// void drive_motor_raw(Raw_Drive input);
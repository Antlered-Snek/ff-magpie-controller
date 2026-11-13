#pragma once

// #include <Preferences.h>
#include "queue_interfaces.h"


// Variables
// extern double cross_couple_k;


// Task
void driver_setup();
void driver_task(void *parameter);
extern TaskHandle_t driver_xHandle;

// Function Declarations
void drive_motor_raw(Raw_Drive input);
void update_encoder_direction(Raw_Drive command);
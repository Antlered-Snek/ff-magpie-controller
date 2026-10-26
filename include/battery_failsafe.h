#pragma once

#include <Arduino.h>

// Variables
const int SERIAL2_MSG_SIZE = 6;


// Function
void batteryFailsafe_setup();
void batteryFailsafe_task(void *parameter);
extern TaskHandle_t batteryFailsafe_xHandle;
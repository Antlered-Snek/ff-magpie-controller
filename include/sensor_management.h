#pragma once

#include <Arduino.h>



// Functions
void sensorManagement_setup();
void sensorManagement_task(void *parameter);
extern TaskHandle_t sensorManagement_xHandle;

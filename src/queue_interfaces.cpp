#include <Arduino.h>
#include "queue_interfaces.h"


QueueHandle_t battery_voltage		= NULL;
QueueHandle_t rangefinder			= NULL;
QueueHandle_t filtered_accel		= NULL;
QueueHandle_t twist					= NULL;
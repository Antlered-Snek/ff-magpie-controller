#include <Arduino.h>
#include "queue_interfaces.h"


// Queue Handler
	// Sensors
QueueHandle_t battery_voltage		= NULL;
QueueHandle_t rangefinder			= NULL;
QueueHandle_t measured_twist		= NULL;

	// Main
QueueHandle_t desired_twist			= NULL;
QueueHandle_t raw_drive				= NULL;
QueueHandle_t telemetry_data		= NULL;
QueueHandle_t new_pid_coeffs		= NULL;
QueueHandle_t grab					= NULL;
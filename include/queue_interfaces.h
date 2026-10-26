#pragma once

#include <Arduino.h>



// Queue Handles
	// Sensors
extern QueueHandle_t battery_voltage;
extern QueueHandle_t rangefinder;
extern QueueHandle_t filtered_accel;
extern QueueHandle_t twist;


// Mailbox Formats
typedef struct {
	uint16_t cell1_mv;
	uint16_t cell2_mv;
} Battery_Voltage;



// Queue Setup
inline void initialize_queue_interfaces() {
	// Sensors
	battery_voltage = xQueueCreate(1, sizeof(Battery_Voltage));
}
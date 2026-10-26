#include <Arduino.h>
#include "sensor_management.h"
#include "pins.h"
#include "queue_interfaces.h"



TaskHandle_t sensorManagement_xHandle = NULL;


void sensorManagement_setup() {
	// Task Creation
	xTaskCreatePinnedToCore(
		sensorManagement_task,		// Task Name
		"Battery Failsafe Task",	// Task name
		8192,						// Stack size
		NULL,						// Parameters
		1,							// Priority
		&sensorManagement_xHandle,	// Task Handle
		0							// Core 0: Sensor Collection
	);	
}



void sensorManagement_task(void *parameter) {
	while(true) {
		// Battery Voltage
		Battery_Voltage battery;
		xQueueReceive(battery_voltage, &battery, 0);
		Serial.printf("cell1: %10d cell2: %10d", battery.cell1_mv, battery.cell2_mv);	// Debug
	}
	
}
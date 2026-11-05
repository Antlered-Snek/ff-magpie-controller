#include <Arduino.h>
#include "rangefinder.h"
#include "queue_interfaces.h"


VL53L1X tof;

// Task
TaskHandle_t rangefinder_xHandle = NULL;

void rangefinder_setup() {
	Serial.println("Rangefinder Task Setup:");
	Serial.println("     Desc: reading ceiling height from a VL53L1x ToF Rangefinder\n");

	tof.setTimeout(500);
	if (!tof.init()) {  Serial.println("LiDAR got fucked!");    while(1) {vTaskDelay(pdMS_TO_TICKS(1000));} }
	tof.setDistanceMode(VL53L1X::Long);
	tof.setMeasurementTimingBudget(50000);    // in us
	tof.startContinuous(50);                  // in ms
	Serial.println("> VL53L1x initialized...");

	// Task Creation
	xTaskCreatePinnedToCore(
		rangefinder_task,		// Task Function
		"Rangefinder Task",		// Task name
		8192,					// Stack size
		NULL,					// Parameters
		1,						// Priority
		&rangefinder_xHandle,	// Task Handle
		0						// Core 0: Sensor Collection
	);
	Serial.println("> Rangefinder Task created!");
}

void rangefinder_task(void *paramater) {
	// Time
	static constexpr TickType_t xFrequency = pdMS_TO_TICKS(200);     // Consistent 5Hz, 200ms every loop
	static TickType_t xLastWakeTime = xTaskGetTickCount();
	
	while(true) {
		// Read and Send
		Rangefinder sent;
		tof.read();
  		sent.distance = tof.ranging_data.range_mm + TOF_OFFSET; // in mm
		xQueueOverwrite(rangefinder, &sent);

		// Fixed Delay
		vTaskDelayUntil( &xLastWakeTime, xFrequency );
	}
}
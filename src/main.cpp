

#include <Arduino.h>

#include "pins.h"
#include "battery_failsafe.h"
#include "controller.h"
#include "driver.h"
#include "queue_interfaces.h"
#include "odometry.h"
#include "pilot.h"


void setup() {
	// Serial for Debugging
	Serial.begin(115200);

	// Queue Setup
	initialize_queue_interfaces();

	// Task Setups
	batteryFailsafe_setup();
	controller_setup();
	driver_setup();
	odometry_setup();
	pilot_setup();
}

void loop() { vTaskDelete(NULL); }
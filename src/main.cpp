

#include <Arduino.h>
#include <Wire.h>

#include "battery_failsafe.h"
#include "controller.h"
#include "driver.h"
#include "queue_interfaces.h"
#include "odometry.h"
#include "pilot.h"
#include "rangefinder.h"
#include "grabber.h"


void setup() {
	// Initializing I2C and Serial for Debugging
	Serial.begin(115200);
	Wire.begin();
    Wire.setClock(400000); // 400kHz Fast Mode

	// Queue Setup
	initialize_queue_interfaces();

	// Task Setups
	// batteryFailsafe_setup();
	// rangefinder_setup();
	pilot_setup();
	driver_setup();
	odometry_setup();
	controller_setup();
	grabber_setup();
}

void loop() { vTaskDelete(NULL); }
#include <Arduino.h>
#include <Preferences.h>
#include "grabber.h"
#include "pins.h"


// Macros
#define MOVE_GRABBER	servo.writeMicroseconds(deployment_active ? servo_positions.deployment_us : servo_positions.storage_us)
#define ACTIVATE_MAG	digitalWrite(ELECTROMAG_PIN, deployment_active);


// Variables
Servo servo;
Servo_Positions servo_positions{ SERVO_LIMIT.DEF_us, SERVO_LIMIT.DEF_us };


// Task
TaskHandle_t grabber_xHandle = NULL;


void grabber_setup() {
	Serial.println("Grabber Task Setup:");
	Serial.println("     Desc: grabbing fasteners using an electromagnet and servo\n");

	// Getting Servo Preferences
	if (!read_servo_positions(servo_positions)) {
		Serial.println("Could not open servo preferences. Retaining Middle Position as Default.");
	}
	Serial.println("> Servo preferences read...");

	// Servo Setup
	servo.attach(SERVO_PIN);
	servo.writeMicroseconds(servo_positions.storage_us);
	Serial.println("> Servo initialized...");

	// Electromagnet Setup
	pinMode(ELECTROMAG_PIN, OUTPUT);
	digitalWrite(ELECTROMAG_PIN, LOW);
	Serial.println("> Electromagnet initialized...");

	// Task Creation
	xTaskCreatePinnedToCore(
		grabber_task,			// Task Function
		"Grabber Task",			// Task name
		8192,					// Stack size
		NULL,					// Parameters
		1,						// Priority
		&grabber_xHandle,		// Task Handle
		1						// Core 1: Time-Critical Code
	);
	Serial.println("> Grabber Task created!");
}

void grabber_task(void *paramater) {
	bool deployment_active = false;
	while(true) {
		// Getting New Preferences
		Servo_Positions update{};
		if (servo_update != nullptr && xQueueReceive(servo_update, &update, 0) == pdPASS) {
			servo_positions = update;
			MOVE_GRABBER;
		}

		// Getting commands to move grabber
		Grabber received{};
		if (xQueueReceive(grab, &received, pdMS_TO_TICKS(50)) == pdPASS) {
			deployment_active = received.state;
			MOVE_GRABBER;
			ACTIVATE_MAG;
			Serial.printf("Toggling grabber!\n");
			Serial.printf("   - Deployment State: %s\n", deployment_active ? "True" : "False");
			Serial.printf("   - Servo Ouput ms  : %d\n", deployment_active ? servo_positions.deployment_us : servo_positions.storage_us);
			Serial.printf("\n\n");
		}
	}
}


// Function Definitions
bool servo_beyond_limits(const Servo_Positions &positions) {
	const bool    storage_out_of_range = (   positions.storage_us < SERVO_LIMIT.MIN_us) || (   positions.storage_us > SERVO_LIMIT.MAX_us);
	const bool deployment_out_of_range = (positions.deployment_us < SERVO_LIMIT.MIN_us) || (positions.deployment_us > SERVO_LIMIT.MAX_us);
	return (storage_out_of_range || deployment_out_of_range);
}

bool read_servo_positions(Servo_Positions &positions) {
	
	// Getting Preferences
	Preferences preferences;
	if (!preferences.begin("grabber", true)) { return false; }
	positions.storage_us	= preferences.getUShort("storage", SERVO_LIMIT.DEF_us);
	positions.deployment_us	= preferences.getUShort("deployment", SERVO_LIMIT.DEF_us);
	preferences.end();

	// Limits
	if (servo_beyond_limits(positions)) {
		Serial.println("Stored servo position is invalid. Retaining Middle Position as Default.");
		positions = {SERVO_LIMIT.DEF_us, SERVO_LIMIT.DEF_us};
	}
	return true;
}

void store_servo_positions(const Servo_Positions &positions) {
	if (servo_beyond_limits(positions)) { return; }

	Preferences preferences;
	if (!preferences.begin("grabber", false)) { return; }
	preferences.putUShort("storage",	positions.storage_us);
	preferences.putUShort("deployment", positions.deployment_us);
	preferences.end();
}

#include <Arduino.h>
#include "grabber.h"
#include "pins.h"


Servo servo;


// Task
TaskHandle_t grabber_xHandle = NULL;

void grabber_setup() {
	Serial.println("Grabber Task Setup:");
	Serial.println("     Desc: grabbing fasteners using an electromagnet and servo\n");

	// Servo Setup
	servo.attach(SERVO_PIN);
	servo.writeMicroseconds(servo_position[0]);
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
	while(true) {
		Grabber received;
		xQueueReceive(grab, &received, portMAX_DELAY);		// Waiting indefinitely

		servo.writeMicroseconds(servo_position[received.state]);
		digitalWrite(ELECTROMAG_PIN, received.state);
	}
}



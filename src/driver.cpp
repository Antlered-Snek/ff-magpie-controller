#include <Arduino.h>
#include "driver.h"
#include "pins.h"
#include "queue_interfaces.h"


// Task
TaskHandle_t driver_xHandle = NULL;

void driver_setup() {
	Serial.println("Driver Task Setup:");
	Serial.println("     Desc: motor pwm driver\n");

	// Motor PWM Setup (PWM Channels 0-3 are taken)
	const int MOT_PWM_FREQ	= 25000;		// Inaudible 25kHz
	const int MOT_PWM_RES	= 10;			// 10-bit => 0 - 1023
	ledcSetup(MOT_L_0_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_L_0_PIN, MOT_L_0_CHANNEL);
	ledcSetup(MOT_L_1_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_L_1_PIN, MOT_L_1_CHANNEL);
	ledcSetup(MOT_R_0_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_R_0_PIN, MOT_R_0_CHANNEL);
	ledcSetup(MOT_R_1_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_R_1_PIN, MOT_R_1_CHANNEL);
	Serial.println("> PWM Channels and Pins initialized...");
	ledcWrite(MOT_L_0_CHANNEL, 0);
	ledcWrite(MOT_L_1_CHANNEL, 0);
	ledcWrite(MOT_R_0_CHANNEL, 0);
	ledcWrite(MOT_R_1_CHANNEL, 0);

	// Task Creation
	xTaskCreatePinnedToCore(
		driver_task,			// Task Function
		"Driver Task",			// Task name
		8192,					// Stack size
		NULL,					// Parameters
		1,						// Priority
		&driver_xHandle,		// Task Handle
		1						// Core 1: Time-Critical Code
	);
	Serial.println("> Driver Task created!");
}

void driver_task(void *paramater) {
	while(true) {
		// Accept raw_drive queue
		Raw_Drive pwm_command;
		xQueueReceive(raw_drive, &pwm_command, portMAX_DELAY);		// Wait Indefinitely until a new command is received
		// drive_motor_raw_slow_decay(pwm_command);
		drive_motor_raw_fast_decay(pwm_command);
		Serial.printf("Safety-converted PWM command: %d\n", pwm_command.pwm);
	}
}



// Function Definitions
void drive_motor_raw_slow_decay(Raw_Drive input) {
	// Using Slow-Decay on DRV8833
	static const int PWM_HIGH = 1023;

	// Stopping
	const bool will_stop = (input.direction.left == 0) && (input.direction.right == 0);
	if (will_stop) {
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, 0);
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, 0);
		return;
	}

	// Right Motor
	if (input.direction.right == 1) {
		ledcWrite(MOT_R_0_CHANNEL, PWM_HIGH);
		ledcWrite(MOT_R_1_CHANNEL, input.pwm);
	}
	else {
		ledcWrite(MOT_R_0_CHANNEL, input.pwm);
		ledcWrite(MOT_R_1_CHANNEL, PWM_HIGH);
	}

	// Left Motor
	if (input.direction.left == 1) {
		ledcWrite(MOT_L_0_CHANNEL, PWM_HIGH);
		ledcWrite(MOT_L_1_CHANNEL, input.pwm);
	}
	else {
		ledcWrite(MOT_L_0_CHANNEL, input.pwm);
		ledcWrite(MOT_L_1_CHANNEL, PWM_HIGH);
	}
}

void drive_motor_raw_fast_decay(Raw_Drive input) {
	// Using Fast-Decay on DRV8833
	static const int PWM_LOW = 0;

	// Stopping
	const bool will_stop = (input.direction.left == 0) && (input.direction.right == 0);
	if (will_stop) {
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, 0);
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, 0);
		return;
	}

	// Right Motor
	if (input.direction.right == 1) {
		ledcWrite(MOT_R_0_CHANNEL, input.pwm);
		ledcWrite(MOT_R_1_CHANNEL, PWM_LOW);
	}
	else {
		ledcWrite(MOT_R_0_CHANNEL, PWM_LOW);
		ledcWrite(MOT_R_1_CHANNEL, input.pwm);
	}

	// Left Motor
	if (input.direction.left == 1) {
		ledcWrite(MOT_L_0_CHANNEL, input.pwm);
		ledcWrite(MOT_L_1_CHANNEL, PWM_LOW);
	}
	else {
		ledcWrite(MOT_L_0_CHANNEL, PWM_LOW);
		ledcWrite(MOT_L_1_CHANNEL, input.pwm);
	}
}
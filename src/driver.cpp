#include <Arduino.h>
#include "driver.h"
#include "pins.h"


// Task
TaskHandle_t driver_xHandle = NULL;

void driver_setup() {
	Serial.println("Driver Task Setup:");
	Serial.println("     Desc: motor pwm driver\n");

	// Motor PWM Setup (PWM Channels 4-7 used)
	const int MOT_PWM_FREQ	= 25000;		// Inaudible 25kHz
	const int MOT_PWM_RES	= 10;			// 10-bit => 0 - 1023
	ledcSetup(MOT_L_0_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_L_0_PIN, MOT_L_0_CHANNEL);
	ledcSetup(MOT_L_1_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_L_1_PIN, MOT_L_1_CHANNEL);
	ledcSetup(MOT_R_0_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_R_0_PIN, MOT_R_0_CHANNEL);
	ledcSetup(MOT_R_1_CHANNEL, MOT_PWM_FREQ, MOT_PWM_RES);		ledcAttachPin(MOT_R_1_PIN, MOT_R_1_CHANNEL);
	vTaskDelay(pdMS_TO_TICKS(100));
	ledcWrite(MOT_L_0_CHANNEL, 0);
	ledcWrite(MOT_L_1_CHANNEL, 0);
	ledcWrite(MOT_R_0_CHANNEL, 0);
	ledcWrite(MOT_R_1_CHANNEL, 0);
	Serial.println("> PWM Channels and Pins initialized...");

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
	Raw_Drive command{};
	while(true) {
		xQueueReceive(raw_drive, &command, portMAX_DELAY);		// Wait indefinitely until PWM command is received
		drive_motor_raw(command);
	}
}



// Function Definitions
void update_encoder_direction(Raw_Drive command) {
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		encoder.direction.right = command.direction.right * DIREC_MULT;
		encoder.direction.left  = command.direction.left  * DIREC_MULT;
		xSemaphoreGive(encoder.modify);
	}
}

void drive_motor_raw(Raw_Drive command) {
	update_encoder_direction(command);
	const int8_t right_direction = command.direction.right * DIREC_MULT;
	const int8_t left_direction  = command.direction.left * DIREC_MULT;

	// Braking then Coasting
	const bool is_stopping = (command.direction.right == 0) && (command.direction.left == 0);
	if (is_stopping) {
		ledcWrite(MOT_R_0_CHANNEL, 1023);
		ledcWrite(MOT_R_1_CHANNEL, 1023);
		ledcWrite(MOT_L_0_CHANNEL, 1023);
		ledcWrite(MOT_L_1_CHANNEL, 1023);

		vTaskDelay(pdMS_TO_TICKS(1500));		// Brake -> Coast after 1.5 seconds

		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, 0);
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, 0);
	}

	// Right Wheel
	if (right_direction == 1) {				// Forward
		ledcWrite(MOT_R_0_CHANNEL, command.right_pwm);
		ledcWrite(MOT_R_1_CHANNEL, 0);
	}
	else {				// Backward
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, command.right_pwm);
	}

	// Left Wheel
	if (left_direction == 1) {					// Forward
		ledcWrite(MOT_L_0_CHANNEL, command.left_pwm);
		ledcWrite(MOT_L_1_CHANNEL, 0);
	}
	else {				// Backward
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, command.left_pwm);
	}
}
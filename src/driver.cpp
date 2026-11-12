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
	// pinMode(MOT_L_0_PIN, OUTPUT);
	// pinMode(MOT_L_1_PIN, OUTPUT);
	// pinMode(MOT_R_0_PIN, OUTPUT);
	// pinMode(MOT_R_1_PIN, OUTPUT);
	// vTaskDelay(pdMS_TO_TICKS(100));
	// digitalWrite(MOT_L_0_PIN, LOW);
	// digitalWrite(MOT_L_1_PIN, LOW);
	// digitalWrite(MOT_R_0_PIN, LOW);
	// digitalWrite(MOT_R_1_PIN, LOW);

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
		// static const int PWM_LOW = 0;
		// static const int PWM_MAX = 1023;

	// Stopping
	const bool will_stop = (input.direction.left == 0) && (input.direction.right == 0);
	if (will_stop) {
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, 0);
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, 0);
		Serial.println("Stop!");
		return;
	}

	// Cross-coupling
	static const double K = 0.01;
	double left_speed = 0.0;
	double right_speed = 0.0;

	// Read velocity
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		left_speed  = encoder.velocities.left;
		right_speed = encoder.velocities.right;
		xSemaphoreGive(encoder.modify);
	}

	// Calculate Velocity Error
	const double left_magnitude  = (left_speed < 0.0)  ? -left_speed  : left_speed;
	const double right_magnitude = (right_speed < 0.0) ? -right_speed : right_speed;
	const double speed_error = left_magnitude - right_magnitude;

	// Set PWM
	uint16_t left_pwm  = input.pwm - static_cast<int>(K * speed_error);
	uint16_t right_pwm = input.pwm + static_cast<int>(K * speed_error);
	left_pwm  = constrain(left_pwm , 0, 1023);
	right_pwm = constrain(right_pwm, 0, 1023);

	// Right Motor
	if (input.direction.right == 1) {
		ledcWrite(MOT_R_0_CHANNEL, right_pwm);
		ledcWrite(MOT_R_1_CHANNEL, 0);
	}
	else {
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, right_pwm);
	}

	// Left Motor
	if (input.direction.left == 1) {
		ledcWrite(MOT_L_0_CHANNEL, left_pwm);
		ledcWrite(MOT_L_1_CHANNEL, 0);
	}
	else {
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, left_pwm);
	}
}
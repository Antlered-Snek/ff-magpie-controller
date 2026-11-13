#include <Arduino.h>
#include "driver.h"
#include "pins.h"


double cross_couple_k = 0.0;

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

	cross_couple_k = get_cross_couple_constant();
	Serial.println("> Cross coupling constant initialized...");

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
	// Time
	static constexpr TickType_t xFrequency = pdMS_TO_TICKS(20);     // Consistent 50Hz, 20ms every loop
	static TickType_t xLastWakeTime = xTaskGetTickCount();

	// Variables
	Raw_Drive pwm_command{};
	Cross_Coupling_Update new_k{};
	double angular_velocity = 0.0;
	uint16_t left_pwm, right_pwm;

	while(true) {
		// Receive queues
		const bool update_pwm	= (xQueueReceive(raw_drive, &pwm_command, 0) == pdPASS);
		const bool update_k		= (xQueueReceive(cross_coupling, &new_k, 0)  == pdPASS);
		xQueueReceive(gyro_angular, &angular_velocity, 0);
		
		// Run if updates are needed
		if (update_k  ) { cross_couple_k = new_k.gain; }
		if (update_pwm) {
			update_encoder_direction(&pwm_command);
			left_pwm  = pwm_command.pwm;
			right_pwm = pwm_command.pwm;
			Serial.printf("Received PWM command: %d\n", pwm_command.pwm);
		}
		
		// Drive motor every loop
		drive_motor_raw_fast_decay(&left_pwm, &right_pwm, pwm_command, angular_velocity);

		// Fixed Delay
		vTaskDelayUntil( &xLastWakeTime, xFrequency );
	}
}



// Function Definitions
void update_encoder_direction(const Raw_Drive *command) {
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		encoder.direction.right = command->direction.right;
		encoder.direction.left  = command->direction.left;
		xSemaphoreGive(encoder.modify);
	}
}

void drive_motor_raw_fast_decay(uint16_t *left_pwm, uint16_t *right_pwm, Raw_Drive input, double angular_velocity) {
	// Using Fast-Decay on DRV8833
		// static const int PWM_LOW = 0;
		// static const int PWM_MAX = 1023;

	// Stopping
	static bool was_moving = false;
	const bool will_stop = (input.direction.left == 0) && (input.direction.right == 0);
	if (will_stop && was_moving) {
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, 0);
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, 0);
		Serial.println("Stop!");
		was_moving = false;
		return;
	}
	else if ( will_stop && !was_moving)	{ return; }
	else if (!will_stop && !was_moving)	{ was_moving = true; }

	// calculate_cross_couple(left_pwm, right_pwm, input);
	const bool is_linear_motion = (input.direction.left == input.direction.right);
	if (is_linear_motion) { calculate_gyro_straight_line(left_pwm, right_pwm, input, angular_velocity); }

	// Right Motor
	if (input.direction.right == 1) {
		ledcWrite(MOT_R_0_CHANNEL, *right_pwm);
		ledcWrite(MOT_R_1_CHANNEL, 0);
	}
	else {
		ledcWrite(MOT_R_0_CHANNEL, 0);
		ledcWrite(MOT_R_1_CHANNEL, *right_pwm);
	}

	// Left Motor
	if (input.direction.left == 1) {
		ledcWrite(MOT_L_0_CHANNEL, *left_pwm);
		ledcWrite(MOT_L_1_CHANNEL, 0);
	}
	else {
		ledcWrite(MOT_L_0_CHANNEL, 0);
		ledcWrite(MOT_L_1_CHANNEL, *left_pwm);
	}
}

double get_cross_couple_constant() {
	double result;
	Preferences preferences;
	preferences.begin("cross-couple", true);
	if (preferences.isKey("k"))	{ result = preferences.getDouble("k"); }
	else						{ result = 0.00; }	// Default Value
	return result;
}

void store_cross_couple_constant(double k) {
	Preferences preferences;
	preferences.begin("cross-couple", false);
	preferences.putDouble("k", k);
	preferences.end();
}

void calculate_cross_couple(uint16_t *left_pwm, uint16_t *right_pwm, Raw_Drive input) {
	
	static double left_speed  = 0.0;
	static double right_speed = 0.0;

	// Read velocity
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		left_speed  = encoder.velocities.left;
		right_speed = encoder.velocities.right;
		xSemaphoreGive(encoder.modify);
	}

	// Calculate Velocity Error
	const double left_magnitude  = ( left_speed < 0.0) ? -left_speed  : left_speed;
	const double right_magnitude = (right_speed < 0.0) ? -right_speed : right_speed;
	const double speed_error = left_magnitude - right_magnitude;

	// Set PWM
	const double correction = cross_couple_k * speed_error;
	*left_pwm  = clamp_pwm(input.pwm - correction);
	*right_pwm = clamp_pwm(input.pwm + correction);

	// Debug
	const  int prescaler = 3;
	static int counter   = 0;
	if (counter >= prescaler) {
		counter = 0;
		Serial.printf("Left: %4.2fm/s | %4d    //    Right PWM: %4.2fm/s | %4d\n",
			encoder.velocities.left , *left_pwm,
			encoder.velocities.right, *right_pwm
		);
	}
	else { counter++; }
	
}
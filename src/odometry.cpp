


#include <Arduino.h>
#include <Wire.h>
#include "odometry.h"
#include "pins.h"


#define DEBUG_ENCODERS			Serial.printf("Encoder Ticks    |    Left: %6d ticks   Right: %6d ticks\n", encoder.pulses.left, encoder.pulses.right)
#define DEBUG_VELOCITY 			Serial.printf("Linear Velocity: %6.2fm/s        Angular Velocity: %6.2fdeg/s\n", sent.linear, sent.angular*RAD_TO_DEG)
#define DEBUG_LINEAR_VELOCITY 	Serial.printf("Linear Velocity: %6.2fm/s    |    Left: %6.2fm/s   Right: %6.2fm/s\n", sent.linear, encoder.velocities.left, encoder.velocities.right)


double gyro_z_offset = 0.0;
TaskHandle_t odometry_xHandle = NULL;


// Task
void odometry_task(void *parameter) {
	// Time
	static constexpr TickType_t xFrequency = pdMS_TO_TICKS(20);     // Consistent 50Hz, 20ms every loop
	static TickType_t xLastWakeTime = xTaskGetTickCount();
	const double delta_time = 0.02;

	while (true) {
		// Read Data
		Twist sent;
		sent.angular = read_gyro_z_rads();
		sent.linear  = read_wheel_encoders(delta_time);
		
		// Complementary Filter on Angular Velocity
		// static constexpr float GYRO_MULT = 0.2;
		// static constexpr float ODOM_MULT = 1.0 - GYRO_MULT;

		
		// Send Measurement
		xQueueOverwrite(measured_twist, &sent);

		// Debug Options
		const int prescaler = 20;
		static int counter = 0;
		if (counter >= prescaler) {
			// DEBUG_ENCODERS;
			// DEBUG_VELOCITY;
			DEBUG_LINEAR_VELOCITY;
		}
		else { counter++; }
		

		// Fixed Delay
		vTaskDelayUntil( &xLastWakeTime, xFrequency );
	}
}


void odometry_setup() {
	Serial.println("Odometry Task Setup:");
	Serial.println("     Desc: Twist measurement through Wheel Encoders and MPU6050\n");

    // Setup Struct
	encoder.pulses.left = 0;
	encoder.pulses.right = 0;
	encoder.previous_pulses.left = 0;
	encoder.previous_pulses.right = 0;
	encoder.direction.left  = 0;
	encoder.direction.right = 0;
	encoder.velocities.left  = 0.0;
	encoder.velocities.right = 0.0;
	Serial.println("> Encoder Object initialized...");
	
	if (!init_mpu6050()) {
		Serial.println("> !MPU6050 initialization failed!");
		while (true) { vTaskDelay(pdMS_TO_TICKS(1000)); }
	}
	gyro_z_offset = get_gyro_calibration();
	Serial.println("> MPU6050 initialized...");

	// Interrupt Setup
	pinMode(MOT_R_ENCODER, INPUT);	// External Pull-ups required
	pinMode(MOT_L_ENCODER, INPUT);	// External Pull-ups required
	attachInterrupt( digitalPinToInterrupt(MOT_R_ENCODER) , right_encoder_ISR, RISING);
	attachInterrupt( digitalPinToInterrupt(MOT_L_ENCODER) ,  left_encoder_ISR, RISING);
	Serial.println("Encoder Interrupts initialized...");

	// Setup Mutex
	encoder.modify = xSemaphoreCreateMutex();
	if (encoder.modify == NULL) { Serial.println("Mutex creation failed!"); }
	Serial.println("> Mutex created...");

	// Task
	xTaskCreatePinnedToCore(
		odometry_task,				// Task function
		"Odometry Task",			// Task name
		8192,						// Stack size (bytes), memory given to this task
		NULL,						// Parameters
		1,							// Priority (always set to 1 unless you know what ur doing)
		&odometry_xHandle,			// Task handle
		1							// Core 1 : Time-Critical
	);
	Serial.println("Odometry Task created!\n\n");
}















// Function Definitions
	// Wheel Encoders
void IRAM_ATTR right_encoder_ISR() { ++encoder.pulses.right; }
void IRAM_ATTR left_encoder_ISR()  { ++encoder.pulses.left;  }

double read_wheel_encoders(float delta_time) {
	// Safely read wheel direction
	int8_t right_direction = 0;
	int8_t  left_direction = 0;
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		right_direction = encoder.direction.right;
		left_direction  = encoder.direction.left;
		xSemaphoreGive(encoder.modify);
	}

	// Safely read encoder pulse counts
	portENTER_CRITICAL(&encoder_mux);
	const uint32_t total_left_pulses  = encoder.pulses.left;
	const uint32_t total_right_pulses = encoder.pulses.right;
	portEXIT_CRITICAL(&encoder_mux);

	const uint32_t left_pulses = total_left_pulses - encoder.previous_pulses.left;
	const uint32_t right_pulses = total_right_pulses - encoder.previous_pulses.right;
	encoder.previous_pulses.left = total_left_pulses;
	encoder.previous_pulses.right = total_right_pulses;

    // Wheel Constants (Modify for different wheels)
	static constexpr float diameter = 0.065;		// Meters
	static constexpr float pulses_per_revolution = 20;	
	static constexpr float METERS_PER_PULSE = PI * diameter / pulses_per_revolution;

	const double left_velocity  = (left_pulses  * METERS_PER_PULSE * left_direction ) / delta_time;
	const double right_velocity = (right_pulses * METERS_PER_PULSE * right_direction) / delta_time;

	const double alpha = 0.2;
	static double filtered_left_velocity  = 0.0;
	static double filtered_right_velocity = 0.0;
	filtered_left_velocity	+= alpha * (left_velocity  - filtered_left_velocity);
	filtered_right_velocity	+= alpha * (right_velocity - filtered_right_velocity);

	// Safely store wheel velocities
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		encoder.velocities.left	 = filtered_left_velocity;
		encoder.velocities.right = filtered_right_velocity;
		xSemaphoreGive(encoder.modify);
	}

	// Return
    // double linear_velocity  = (filtered_right_velocity + filtered_left_velocity) / 2.0;
    double linear_velocity  = filtered_right_velocity;		// Testing purposes
	return linear_velocity;
}

	// MPU6050
bool init_mpu6050() {
    // Waking up the MPU6050
    Wire.beginTransmission(MPU6050_ADDR);
    Wire.write(MPU6050_PWR_MGMT_1);
    Wire.write(0x00); // Clear sleep bit
    if(Wire.endTransmission()) { return false; }
    vTaskDelay(pdMS_TO_TICKS(100)); // Give the sensor time to stabilize after waking

    // Configuring Accelerometer range (e.g., +/- 2g)
    Wire.beginTransmission(MPU6050_ADDR);
    Wire.write(0x1C); // ACCEL_CONFIG
    Wire.write(0x00); // 0x00 = +/- 2g
    if(Wire.endTransmission()) { return false; }

    // Configuring Gyroscope range (e.g., +/- 250 deg/s)
    Wire.beginTransmission(MPU6050_ADDR);
    Wire.write(0x1B); // GYRO_CONFIG
    Wire.write(0x00); // 0x00 = +/- 250 deg/s
    if(Wire.endTransmission()) { return false; }

	vTaskDelay(pdMS_TO_TICKS(100)); // Allow sensor to stabilize
    return true;

}

int16_t read_gyro_z_raw() {
	if (xSemaphoreTake(i2c_semaphore, pdMS_TO_TICKS(10)) == pdFAIL) { return 0; }
	// Point to the Gyro Z high register
	Wire.beginTransmission(MPU6050_ADDR);
	Wire.write(MPU6050_GYRO_ZOUT_H);
	if (Wire.endTransmission(false) != 0) {	return 0; }

	// Request 2 bytes (High and Low for Z-axis)
	uint8_t bytesReceived = Wire.requestFrom((uint8_t)MPU6050_ADDR, (size_t)2);
	if (bytesReceived != 2) { return 0; }

	// Interpret bytes
	uint16_t raw = ((uint16_t)Wire.read() << 8) | Wire.read();
	xSemaphoreGive(i2c_semaphore);
    int32_t gyro_z = (raw & 0x8000) ? (int32_t)raw - 0x10000 : raw;
    gyro_z = -gyro_z;
	return gyro_z;
}

void calibrate_gyro_z() {
	vTaskPrioritySet(NULL, 2);		// Start of Calibration
    double total = 0.0;
    for (uint16_t sample = 0; sample < GYRO_Z_CALIBRATION_SAMPLES; ++sample) {
        total += read_gyro_z_filtered_raw();
        vTaskDelay(2);
    }
	gyro_z_offset = total / GYRO_Z_CALIBRATION_SAMPLES;
	vTaskPrioritySet(NULL, 1);		// End of Calibration

	// Store in Preferences
	Preferences preferences;
	preferences.begin("mpu6050", false);
	preferences.putDouble("gyro_z_offset", gyro_z_offset);
	preferences.end();
}

double get_gyro_calibration() {
	double result;
	Preferences preferences;
	preferences.begin("mpu6050", true);
	if (preferences.isKey("gyro_z_offset"))	{ result = preferences.getDouble("gyro_z_offset"); }
	else									{ result = 0.00; }	// Default Value
	preferences.end();
	return result;
}
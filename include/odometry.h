#pragma once

#include <Preferences.h>

#include "queue_interfaces.h"
#include "pins.h"


// Macros
#define WHEEL_SPEED_FILTER_ALPHA	0.8
#define MPU6050_ADDR        		0x68
#define MPU6050_PWR_MGMT_1 			0x6B
#define MPU6050_GYRO_ZOUT_H			0x47
#define MPU6050_WHO_AM_I			0x75
#define GYRO_Z_FILTER_ALPHA			0.8
#define GYRO_Z_CALIBRATION_SAMPLES	500



// Variables
extern double gyro_z_offset;

// Task
void odometry_setup();
void odometry_task(void *parameter);
extern TaskHandle_t odometry_xHandle;




// Function Declarations
	// Wheel Encoders
double read_wheel_encoders(float delta_time);
inline double read_wheel_encoders_filtered(float delta_time);
void IRAM_ATTR right_encoder_ISR();
void IRAM_ATTR  left_encoder_ISR();
	// MPU6050
bool init_mpu6050();
int16_t read_gyro_z_raw();
inline double read_gyro_z_filtered_raw();
inline double read_gyro_z_rads();
void calibrate_gyro_z();
double get_gyro_calibration();




// Function Definition
double read_wheel_encoders_filtered(float delta_time) {
	static double filtered_wheel_speed = 0.0;
	double wheel_speed = read_wheel_encoders(delta_time);
	filtered_wheel_speed += WHEEL_SPEED_FILTER_ALPHA * (wheel_speed - filtered_wheel_speed);
	return filtered_wheel_speed;
}

double read_gyro_z_filtered_raw() {
	static double filtered_gyro_z_raw = 0.0;
    double gyro_z = read_gyro_z_raw();
	filtered_gyro_z_raw += GYRO_Z_FILTER_ALPHA * (gyro_z - filtered_gyro_z_raw);
    return filtered_gyro_z_raw;
}

double read_gyro_z_rads() {
	// Sensitivity scale factor for +/- 250 deg/s (default state)
	const double GYRO_SCALE_250 = 131.0;
	double gyro_z = read_gyro_z_filtered_raw() - gyro_z_offset;
	double gyro_rads = (gyro_z / GYRO_SCALE_250) * DEG_TO_RAD;
	return gyro_rads;
}
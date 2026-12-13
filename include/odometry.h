#pragma once

#include <Preferences.h>

#include "queue_interfaces.h"





// Macros
#define WHEEL_SPEED_FILTER_ALPHA	0.8
#define MPU6050_ADDR        		0x68
#define MPU6050_PWR_MGMT_1 			0x6B
#define MPU6050_GYRO_ZOUT_H			0x47
#define MPU6050_WHO_AM_I			0x75
#define GYRO_Z_FILTER_ALPHA			0.8
#define GYRO_Z_CALIBRATION_SAMPLES	500

// Constants
constexpr double ODOMETRY_SAMPLE_FREQUENCY_HZ = 50.0;
constexpr uint16_t SENSOR_SAMPLE_CAPACITY = 512;
// 256 samples at 50 Hz cover approximately five seconds.
constexpr uint16_t PID_SAMPLE_CAPACITY = 256;
constexpr double GYRO_SCALE_250 = 131.0;

// Variables
	// Main
extern double gyro_z_offset;
	// FFT capture
extern SemaphoreHandle_t sensor_samples_mutex;
	// Cutoff Frequency Update
extern double gyro_z_filter_alpha;
extern double wheel_speed_filter_alpha;
extern double filtered_gyro_z_raw;




// Task
void odometry_setup();
void odometry_task(void *parameter);
extern TaskHandle_t odometry_xHandle;




// Function Declarations
	// Wheel Encoders
double read_wheel_encoders(float delta_time);
void IRAM_ATTR right_encoder_ISR();
void IRAM_ATTR  left_encoder_ISR();
	// MPU6050
bool init_mpu6050();
int16_t read_gyro_z_raw();
inline double read_gyro_z_filtered_raw();
double read_gyro_z_rads();
inline double filter_gyro_z_raw(double gyro_z);
void calibrate_gyro_z();
double get_gyro_calibration();
bool calculate_alpha(double cutoff_freq_hz, double sample_freq_hz, double &alpha);
SensorCaptureStartResult start_sensor_capture(DSPTarget target);
SensorCaptureStatus get_sensor_capture(DSPTarget target, FFT_Samples &samples);
void clear_sensor_capture(DSPTarget target);
bool start_pid_capture(PID_ControlTarget target, double desired_value, uint32_t duration_ms);
void record_pid_sample(PID_ControlTarget target, double measured_value);
void finish_pid_capture();
enum class PIDCaptureStatus : uint8_t {
	Idle,
	Capturing,
	Complete,
	Unavailable
};
struct PID_Capture {
	double samples[PID_SAMPLE_CAPACITY]{};
	uint16_t sample_count = 0;
	uint16_t sample_capacity = 0;
	double desired_value = 0.0;
	double sample_frequency_hz = 0.0;
	PID_ControlTarget target = PID_ControlTarget::Linear;
};
PIDCaptureStatus get_pid_capture(PID_Capture &capture);
	// FFT
void record_sensor_sample(DSPTarget target, double sample);
	// Cutoff Frequency Update
bool calculate_alpha(double cutoff_freq_hz, double sample_freq_hz, double &alpha);
void process_cutoff_update();
double get_cutoff_frequency(DSPTarget target);
void store_cutoff_frequency(double cutoff_freq_hz, DSPTarget target);



// Function Definitions
double filter_gyro_z_raw(double gyro_z) {
	filtered_gyro_z_raw += gyro_z_filter_alpha * (gyro_z - filtered_gyro_z_raw);
	return filtered_gyro_z_raw;
}

double read_gyro_z_filtered_raw() {
	return filter_gyro_z_raw(read_gyro_z_raw());
}
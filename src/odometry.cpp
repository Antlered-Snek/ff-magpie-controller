


#include <Arduino.h>
#include <Wire.h>
#include <cmath>
#include "odometry.h"
#include "pins.h"
#include "driver.h"


#define DEBUG_ENCODERS			Serial.printf("Encoder Ticks    |    Left: %6d ticks   Right: %6d ticks\n", encoder.pulses.left, encoder.pulses.right)
#define DEBUG_VELOCITY 			Serial.printf("Linear Velocity: %6.2fm/s        Angular Velocity: %6.2fdeg/s\n", sent.linear, sent.angular*RAD_TO_DEG)
#define DEBUG_LINEAR_VELOCITY 	Serial.printf("Linear Velocity: %6.2fm/s    |    Left: %6.2fm/s   Right: %6.2fm/s\n", sent.linear, encoder.velocities.left, encoder.velocities.right)



// Variables
	// Main
double gyro_z_offset = 0.0;
TaskHandle_t odometry_xHandle = NULL;

	// FFT capture
SemaphoreHandle_t sensor_samples_mutex = nullptr;
static double sensor_samples[SENSOR_SAMPLE_CAPACITY]{};
static uint16_t sensor_sample_count = 0;
static DSPTarget sensor_capture_target = DSPTarget::None;
static bool sensor_capture_active = false;
static bool sensor_capture_complete = false;
static double pid_samples[PID_SAMPLE_CAPACITY]{};
static uint16_t pid_sample_count = 0;
static uint16_t pid_target_sample_count = 0;
static PID_ControlTarget pid_capture_target = PID_ControlTarget::Linear;
static double pid_desired_value = 0.0;
static bool pid_capture_active = false;
static bool pid_capture_ended = false;
static bool pid_capture_started = false;

	// Cutoff Frequency Update
double gyro_z_filter_alpha = GYRO_Z_FILTER_ALPHA;
double wheel_speed_filter_alpha = 0.2;
double filtered_gyro_z_raw = 0.0;











// Task
void odometry_task(void *parameter) {
	// Time
	static constexpr TickType_t xFrequency = pdMS_TO_TICKS(20);     // Consistent 50Hz, 20ms every loop
	static TickType_t xLastWakeTime = xTaskGetTickCount();
	constexpr double delta_time = 1.0 / ODOMETRY_SAMPLE_FREQUENCY_HZ;

	while (true) {
		process_cutoff_update();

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
		const int prescaler = 100;
		static int counter = 0;
		if (counter >= prescaler) {
			// DEBUG_ENCODERS;
			// DEBUG_VELOCITY;
			// DEBUG_LINEAR_VELOCITY;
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
	double cutoff_frequency;
	double alpha;
	cutoff_frequency = get_cutoff_frequency(DSPTarget::Encoder);
	if (cutoff_frequency != 0.0) {
		if (calculate_alpha(cutoff_frequency, ODOMETRY_SAMPLE_FREQUENCY_HZ, alpha)) {
			wheel_speed_filter_alpha = alpha;
		} else {
			Serial.println("Stored encoder cutoff is invalid; retaining default filter alpha.");
		}
	}
	cutoff_frequency = get_cutoff_frequency(DSPTarget::Gyrometer);
	if (cutoff_frequency != 0.0) {
		if (calculate_alpha(cutoff_frequency, ODOMETRY_SAMPLE_FREQUENCY_HZ, alpha)) {
			gyro_z_filter_alpha = alpha;
		} else {
			Serial.println("Stored gyrometer cutoff is invalid; retaining default filter alpha.");
		}
	}

	sensor_samples_mutex = xSemaphoreCreateMutex();
	if (sensor_samples_mutex == nullptr) {
		Serial.println("> Sensor sample mutex creation failed!");
	}
	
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

	const double left_velocity  = (left_pulses  * METERS_PER_PULSE * left_direction  * DIREC_MULT) / delta_time;
	const double right_velocity = (right_pulses * METERS_PER_PULSE * right_direction * DIREC_MULT) / delta_time;

	static double filtered_left_velocity  = 0.0;
	static double filtered_right_velocity = 0.0;
	const auto filter_wheel_speed = [](double raw_velocity, double filtered_velocity) {
		const bool at_start_or_stop = raw_velocity == 0.0 || filtered_velocity == 0.0;
		const bool direction_changed = (raw_velocity > 0.0 && filtered_velocity < 0.0) ||
									   (raw_velocity < 0.0 && filtered_velocity > 0.0);
		if (at_start_or_stop || direction_changed) { return raw_velocity; }
		return filtered_velocity + wheel_speed_filter_alpha * (raw_velocity - filtered_velocity);
	};
	filtered_left_velocity  = filter_wheel_speed(left_velocity, filtered_left_velocity);
	filtered_right_velocity = filter_wheel_speed(right_velocity, filtered_right_velocity);
	record_sensor_sample(DSPTarget::Encoder, filtered_right_velocity);

	// Safely store wheel velocities
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		encoder.velocities.left	 = filtered_left_velocity;
		encoder.velocities.right = filtered_right_velocity;
		xSemaphoreGive(encoder.modify);
	}

	// Return
    double linear_velocity  = (filtered_right_velocity + filtered_left_velocity) / 2.0;
    // double linear_velocity  = filtered_right_velocity;		// Testing purposes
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
	if (Wire.endTransmission(false) != 0) {
		xSemaphoreGive(i2c_semaphore);
		return 0;
	}

	// Request 2 bytes (High and Low for Z-axis)
	uint8_t bytesReceived = Wire.requestFrom((uint8_t)MPU6050_ADDR, (size_t)2);
	if (bytesReceived != 2) {
		xSemaphoreGive(i2c_semaphore);
		return 0;
	}

	// Interpret bytes
	uint16_t raw = ((uint16_t)Wire.read() << 8) | Wire.read();
	xSemaphoreGive(i2c_semaphore);
    int32_t gyro_z = (raw & 0x8000) ? (int32_t)raw - 0x10000 : raw;
    gyro_z = -gyro_z;
	return gyro_z;
}


double read_gyro_z_rads() {
	const double gyro_z_raw = read_gyro_z_raw();
	const double filtered_gyro_z = filter_gyro_z_raw(gyro_z_raw) - gyro_z_offset;
	const double angular_velocity = (filtered_gyro_z / GYRO_SCALE_250) * DEG_TO_RAD;
	record_sensor_sample(DSPTarget::Gyrometer, angular_velocity);
	return angular_velocity;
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



	// FFT
SensorCaptureStartResult start_sensor_capture(DSPTarget target) {
	if ((target != DSPTarget::Encoder && target != DSPTarget::Gyrometer) ||
		sensor_samples_mutex == nullptr ||
		xSemaphoreTake(sensor_samples_mutex, pdMS_TO_TICKS(50)) != pdPASS) {
		return SensorCaptureStartResult::Unavailable;
	}

	if (sensor_capture_active) {
		xSemaphoreGive(sensor_samples_mutex);
		return SensorCaptureStartResult::Busy;
	}

	sensor_sample_count = 0;
	sensor_capture_target = target;
	sensor_capture_active = true;
	sensor_capture_complete = false;
	xSemaphoreGive(sensor_samples_mutex);
	return SensorCaptureStartResult::Started;
}

SensorCaptureStatus get_sensor_capture(DSPTarget target, FFT_Samples &samples) {
	if (sensor_samples_mutex == nullptr ||
		xSemaphoreTake(sensor_samples_mutex, pdMS_TO_TICKS(50)) != pdPASS) {
		return SensorCaptureStatus::Unavailable;
	}

	if (target != sensor_capture_target) {
		xSemaphoreGive(sensor_samples_mutex);
		return SensorCaptureStatus::Idle;
	}

	samples.target = target;
	samples.sample_frequency_hz = ODOMETRY_SAMPLE_FREQUENCY_HZ;
	samples.sample_count = sensor_sample_count;
	SensorCaptureStatus status = SensorCaptureStatus::Idle;
	if (sensor_capture_complete) {
		for (uint16_t i = 0; i < samples.sample_count; ++i) {
			samples.samples[i] = sensor_samples[i];
		}
		status = SensorCaptureStatus::Complete;
	} else if (sensor_capture_active) {
		status = SensorCaptureStatus::Capturing;
	}
	xSemaphoreGive(sensor_samples_mutex);
	return status;
}

void clear_sensor_capture(DSPTarget target) {
	if (sensor_samples_mutex == nullptr ||
		xSemaphoreTake(sensor_samples_mutex, portMAX_DELAY) != pdPASS) {
		return;
	}
	if (!sensor_capture_active && target == sensor_capture_target) {
		for (uint16_t i = 0; i < SENSOR_SAMPLE_CAPACITY; ++i) {
			sensor_samples[i] = 0.0;
		}
		sensor_sample_count = 0;
		sensor_capture_target = DSPTarget::None;
		sensor_capture_complete = false;
	}
	xSemaphoreGive(sensor_samples_mutex);
}

void record_sensor_sample(DSPTarget target, double sample) {
	if (sensor_samples_mutex == nullptr) { return; }
	xSemaphoreTake(sensor_samples_mutex, portMAX_DELAY);
	if (sensor_capture_active && target == sensor_capture_target) {
		sensor_samples[sensor_sample_count++] = sample;
		if (sensor_sample_count == SENSOR_SAMPLE_CAPACITY) {
			sensor_capture_active = false;
			sensor_capture_complete = true;
		}
	}
	xSemaphoreGive(sensor_samples_mutex);
}

bool start_pid_capture(PID_ControlTarget target, double desired_value, uint32_t duration_ms) {
	if (sensor_samples_mutex == nullptr ||
		xSemaphoreTake(sensor_samples_mutex, pdMS_TO_TICKS(50)) != pdPASS) {
		return false;
	}

	pid_sample_count = 0;
	const uint32_t requested_samples =
		static_cast<uint32_t>(duration_ms * ODOMETRY_SAMPLE_FREQUENCY_HZ / 1000.0);
	pid_target_sample_count = static_cast<uint16_t>(
		requested_samples == 0 ? 1 :
		requested_samples > PID_SAMPLE_CAPACITY ? PID_SAMPLE_CAPACITY : requested_samples);
	pid_capture_target = target;
	pid_desired_value = desired_value;
	pid_capture_active = true;
	pid_capture_ended = false;
	pid_capture_started = true;
	xSemaphoreGive(sensor_samples_mutex);
	return true;
}

void record_pid_sample(PID_ControlTarget target, double measured_value) {
	if (sensor_samples_mutex == nullptr) { return; }
	xSemaphoreTake(sensor_samples_mutex, portMAX_DELAY);
	if (pid_capture_active && target == pid_capture_target) {
		pid_samples[pid_sample_count++] = measured_value;
		// Stop at the command's sample target, but wait for its timer before publishing.
		if (pid_sample_count == pid_target_sample_count) {
			pid_capture_active = false;
		}
	}
	xSemaphoreGive(sensor_samples_mutex);
}

void finish_pid_capture() {
	if (sensor_samples_mutex == nullptr) { return; }
	xSemaphoreTake(sensor_samples_mutex, portMAX_DELAY);
	if (pid_capture_started) {
		pid_capture_active = false;
		pid_capture_ended = true;
	}
	xSemaphoreGive(sensor_samples_mutex);
}

PIDCaptureStatus get_pid_capture(PID_Capture &capture) {
	if (sensor_samples_mutex == nullptr ||
		xSemaphoreTake(sensor_samples_mutex, pdMS_TO_TICKS(50)) != pdPASS) {
		return PIDCaptureStatus::Unavailable;
	}

	capture.sample_count = pid_sample_count;
	capture.sample_capacity = pid_target_sample_count;
	capture.desired_value = pid_desired_value;
	capture.sample_frequency_hz = ODOMETRY_SAMPLE_FREQUENCY_HZ;
	capture.target = pid_capture_target;
	PIDCaptureStatus status = PIDCaptureStatus::Idle;
	if (!pid_capture_started) {
		status = PIDCaptureStatus::Idle;
	} else if (pid_capture_ended) {
		for (uint16_t i = 0; i < capture.sample_count; ++i) {
			capture.samples[i] = pid_samples[i];
		}
		status = PIDCaptureStatus::Complete;
	} else if (pid_capture_active || pid_sample_count > 0) {
		status = PIDCaptureStatus::Capturing;
	}
	xSemaphoreGive(sensor_samples_mutex);
	return status;
}


	// Cutoff Frequency Update
bool calculate_alpha(double cutoff_freq_hz, double sample_freq_hz, double &alpha) {

	// Return on invalid values
	const bool is_infinite	= !std::isfinite(cutoff_freq_hz) || !std::isfinite(sample_freq_hz);
	const bool is_nonpositive = (cutoff_freq_hz <= 0.0) || (sample_freq_hz <= 0.0);
	const bool is_not_nyquist = cutoff_freq_hz >= (sample_freq_hz / 2.0);
	if (is_infinite || is_nonpositive || is_not_nyquist) { return false; }

	// Calculation Starts
	const double cos_w = std::cos(2.0 * PI * cutoff_freq_hz / sample_freq_hz);
	const double radicand = (cos_w * cos_w) - (4.0 * cos_w) + 3.0;

	const bool radicand_out_of_range = radicand < 0.0 || !std::isfinite(radicand);
	if (radicand_out_of_range) { return false; }

	const double calculated_alpha = (cos_w - 1.0) + std::sqrt(radicand);
	const bool alpha_out_of_range = !std::isfinite(calculated_alpha) || (calculated_alpha <= 0.0) || (calculated_alpha > 1.0);
	if (alpha_out_of_range) { return false; }

	alpha = calculated_alpha;
	return true;
}

void process_cutoff_update() {
	if (cutoff_update == nullptr) { return; }	// Ignore if cutoff_update hasn't been defined yet

	Cutoff_Update update{};
	if (xQueueReceive(cutoff_update, &update, 0) != pdPASS) { return; }		// Get cutoff update, else return

	// Calculate New Alpha
	double alpha;
	const bool cutoff_frequency_is_invalid = !calculate_alpha(update.cutoff_freq_hz, ODOMETRY_SAMPLE_FREQUENCY_HZ, alpha);
	if (cutoff_frequency_is_invalid) {
		Serial.println("Rejected invalid lowpass cutoff update.");
		return;
	}

	double *active_alpha;
	if (update.target == DSPTarget::Encoder) {
		active_alpha = &wheel_speed_filter_alpha;
	}
	else if (update.target == DSPTarget::Gyrometer) {
		active_alpha = &gyro_z_filter_alpha;
	}
	else {
		Serial.println("Rejected lowpass cutoff update with invalid target.");
		return;
	}

	*active_alpha = alpha;
	store_cutoff_frequency(update.cutoff_freq_hz, update.target);

	// Debug message
	Serial.printf("Updated %s filter alpha to %.6f for %.3f Hz cutoff.\n",
				  (update.target == DSPTarget::Encoder) ? "encoder" : "gyrometer",
				  alpha,
				  update.cutoff_freq_hz);
}

double get_cutoff_frequency(DSPTarget target) {
	Preferences preferences;
	bool preferences_opened;
	if		(target == DSPTarget::Encoder)	 { preferences_opened = preferences.begin("encoder-lpf", false); }
	else if (target == DSPTarget::Gyrometer) { preferences_opened = preferences.begin("gyro-lpf", false); }
	else									 { return 0.0; }
	
	if (!preferences_opened) {
		Serial.println("Could not open filter preferences.");
		return 0.0;
	}

	const double cutoff_freq_hz = preferences.isKey("cutoff") ? preferences.getDouble("cutoff") : 0.0;
	preferences.end();
	return cutoff_freq_hz;
}

void store_cutoff_frequency(double cutoff_freq_hz, DSPTarget target) {

	// Choosing Cutoff Frequency Preferences
	Preferences preferences;
	const char *target_string = nullptr;
	switch (target) {
		case		DSPTarget::Encoder:	target_string = "encoder-lpf";		break;
		case		DSPTarget::Gyrometer:	target_string = "gyro-lpf";		break;
		default:	return;
	}

	// Storing value
	preferences.begin(target_string, false);
	preferences.putDouble("cutoff", cutoff_freq_hz);
	preferences.end();
}


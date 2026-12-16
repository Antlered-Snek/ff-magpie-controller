#pragma once

#include <Arduino.h>


// Mutex
extern SemaphoreHandle_t i2c_semaphore;
extern portMUX_TYPE encoder_mux;

// Queue Handler
	// Sensors
extern QueueHandle_t battery_voltage;
extern QueueHandle_t rangefinder;
extern QueueHandle_t measured_twist;

	// Main
extern QueueHandle_t desired_twist;
extern QueueHandle_t pwm_request;
extern QueueHandle_t raw_drive;
extern QueueHandle_t grab;

	// Tuning
extern QueueHandle_t telemetry_data;
extern QueueHandle_t pid_update;
extern QueueHandle_t cutoff_update;
extern QueueHandle_t servo_update;



// Mailbox Formats
typedef struct { uint16_t cell1_mv, cell2_mv; } Battery_Voltage;
typedef struct { double linear, angular; } Twist;
typedef struct { bool servo, magnet; } Grabber;
typedef struct { uint16_t distance; } Rangefinder;

typedef struct { 
	struct { double kp, ki, kd, kvf, ksf; } linear;
	struct { double kp, ki, kd, kvf, ksf; } angular;
	struct { double kp, ki, kd; } yaw;
} PID_Constants;

typedef struct {
	struct { int8_t left, right; } direction;
	uint16_t pwm;
} Pwm_Request;

typedef struct {
	struct { int8_t left, right; } direction;
	uint16_t left_pwm, right_pwm;
} Raw_Drive;

typedef struct {
	Twist move{};
	Grabber grabber{};
	Battery_Voltage battery{};
	Rangefinder rangefinder{};
} Telemetry_Data;

struct EncoderState {
	struct { volatile uint32_t left, right;	} pulses;
	struct { uint32_t left, right;	} previous_pulses;
	struct { int8_t  left, right;	} direction;
	struct { double left, right;	} velocities;
	SemaphoreHandle_t modify;
};
extern EncoderState encoder;

enum class PID_ControlTarget : uint8_t {
	Linear,
	Angular,
	Yaw
};

typedef struct {
	PID_ControlTarget target;
	double kp, ki, kd, kvf, ksf;
} PID_Update;

typedef struct {
	double kvf, ksf;
} Feedforward_Constants;

enum class DSPTarget : uint8_t {
	None,
	Encoder,
	Gyrometer
};

typedef struct {
	double samples[512] = {};
	uint16_t sample_count = 0;
	double sample_frequency_hz = 0.0;
	DSPTarget target = DSPTarget::None;
} FFT_Samples;

typedef struct {
	double cutoff_freq_hz;
	DSPTarget target = DSPTarget::None;
} Cutoff_Update;

typedef struct {
	uint16_t storage_us, deployment_us;
} Servo_Positions;

enum class SensorCaptureStatus : uint8_t {
	Idle,
	Capturing,
	Complete,
	Unavailable
};

enum class SensorCaptureStartResult : uint8_t {
	Started,
	Busy,
	Unavailable
};

// Queue Setup
inline void initialize_queue_interfaces() {
	// I2C Semahore
	i2c_semaphore = xSemaphoreCreateMutex();

	// Sensors
	battery_voltage = xQueueCreate(1, sizeof(Battery_Voltage));
	rangefinder		= xQueueCreate(1, sizeof(Rangefinder));
	measured_twist	= xQueueCreate(1, sizeof(Twist));

	// Main
	desired_twist	= xQueueCreate(1, sizeof(Twist));
	pwm_request		= xQueueCreate(1, sizeof(Pwm_Request));
	raw_drive		= xQueueCreate(1, sizeof(Raw_Drive));
	grab			= xQueueCreate(1, sizeof(Grabber));

	// Tuning
	telemetry_data	= xQueueCreate(1, sizeof(Telemetry_Data));
	pid_update		= xQueueCreate(1, sizeof(PID_Update));
	cutoff_update	= xQueueCreate(1, sizeof(Cutoff_Update));
	servo_update	= xQueueCreate(1, sizeof(Servo_Positions));

	Serial.println("Queue Interfaces initialized...");
}
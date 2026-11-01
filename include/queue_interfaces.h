#pragma once

#include <Arduino.h>



// Queue Handler
	// Sensors
extern QueueHandle_t battery_voltage;
extern QueueHandle_t rangefinder;
extern QueueHandle_t measured_twist;

	// Main
extern QueueHandle_t desired_twist;
extern QueueHandle_t raw_drive;
extern QueueHandle_t telemetry_data;
extern QueueHandle_t pid_update;
extern QueueHandle_t grab;


// Mailbox Formats
typedef struct { uint16_t cell1_mv, cell2_mv; } Battery_Voltage;
typedef struct { double linear, angular; } Twist;
typedef struct { bool state; } Grabber;

typedef struct { 
	struct { double kp, ki; } linear;
	struct { double kp, ki; } angular;
}PID_Constants;

typedef struct {
	struct { int8_t 	left, right; } direction;
	u_int16_t pwm;
} Raw_Drive;

typedef struct {
	Twist move{};
	Grabber grabber{};
	Battery_Voltage battery{};
} Telemetry_Data;

struct {
	struct { uint32_t left, right; } pulses;
	struct { uint32_t left, right; } previous_pulses;
	struct { uint8_t  left, right; } direction;
	SemaphoreHandle_t modify;
} encoder;

enum class PID_ControlTarget : uint8_t {
	Linear,
	Angular
};

typedef struct {
	PID_ControlTarget target;
	double kp, ki;
} PID_Update;


// Queue Setup
inline void initialize_queue_interfaces() {
	// Sensors
	battery_voltage = xQueueCreate(1, sizeof(Battery_Voltage));
	// rangefinder
	measured_twist	= xQueueCreate(1, sizeof(Twist));

	// Main
	desired_twist	= xQueueCreate(1, sizeof(Twist));
	raw_drive		= xQueueCreate(1, sizeof(Raw_Drive));
	telemetry_data	= xQueueCreate(1, sizeof(Telemetry_Data));
	pid_update		= xQueueCreate(1, sizeof(PID_Update));
	grab			= xQueueCreate(1, sizeof(Grabber));
}
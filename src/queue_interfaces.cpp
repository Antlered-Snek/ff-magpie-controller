#include <Arduino.h>
#include "queue_interfaces.h"


// Mutex

SemaphoreHandle_t i2c_semaphore = NULL;
portMUX_TYPE encoder_mux	= portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE i2c_mux		= portMUX_INITIALIZER_UNLOCKED;
EncoderState encoder{};

// Queue Handler
	// Sensors
QueueHandle_t battery_voltage	= NULL;
QueueHandle_t rangefinder		= NULL;
QueueHandle_t measured_twist	= NULL;
QueueHandle_t gyro_angular		= NULL;

	// Main
QueueHandle_t desired_twist		= NULL;
QueueHandle_t raw_drive			= NULL;
QueueHandle_t grab				= NULL;

	// Tuning
QueueHandle_t telemetry_data	= NULL;
QueueHandle_t pid_update		= NULL;
QueueHandle_t cross_coupling	= NULL;
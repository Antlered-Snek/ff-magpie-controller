#include <Arduino.h>
#include "controller.h"
#include "pins.h"
#include "queue_interfaces.h"


// Other
int16_t pack_voltage_mv = 0;


// Task
TaskHandle_t controller_xHandle = NULL;


void controller_setup() {
	// PID Setup
	// pid.SetTunings()
	// static const 
	pid_linear. SetOutputLimits(-1023, 1023);
	pid_angular.SetOutputLimits(-1023, 1023);
	pid_linear. SetMode(AUTOMATIC);
	pid_angular.SetMode(AUTOMATIC);

	// Task Creation
	xTaskCreatePinnedToCore(
		controller_task,			// Task Function
		"Controller Task",			// Task name
		8192,						// Stack size
		NULL,						// Parameters
		1,							// Priority
		&controller_xHandle,		// Task Handle
		0							// Core 0: Sensor Collection
	);	
}



void controller_task(void *parameter) {
	while(true) {
		// Sensors
			// Rangefinder
			// Filtered Acceleration (MPU6050)
			// Twist (Wheel Odometry)
			// Battery Voltage
		Battery_Voltage battery;
		xQueueReceive(battery_voltage, &battery, 0);
		pack_voltage_mv = battery.cell1_mv + battery.cell2_mv;
		
		// Serial.printf("cell1: %10d      cell2: %10d\n", battery.cell1_mv, battery.cell2_mv);	// Debug
		// vTaskDelay(pdMS_TO_TICKS(1000));
		
		// Update PID if Exists
		Sent_PID_Constants received_pid_constants;
		if (xQueueReceive(new_pid_coeffs, &received_pid_constants, 0) == pdPASS) {
			// pid.
		}

		// Update PID
		static const double EPSILON = 0.0001;
		const bool is_turning = fabs(velocity_desired.angular) > EPSILON;
		const bool is_moving  = fabs(velocity_desired.linear)  > EPSILON;
		bool will_update_motors = false; 
		bool will_stop_motors = false; 
		if 		(is_turning) { will_update_motors = pid_angular.Compute(); }
		else if (is_moving ) { will_update_motors = pid_linear. Compute(); }
		else				 { will_stop_motors   = true; }

		// Motor
		if (will_update_motors) update_motors(is_turning, is_moving);
		

		// Send Drive
		// xQueueOverwrite();
	}
	
}




// Function Definitions
void update_motors(bool is_turning, bool is_moving) {
	Raw_Drive sent;
	sent.pwm  = convert_to_slow_decay(fabs(pwm_output), pack_voltage_mv);
	if (is_turning) {
		sent.direction.left  = (velocity_desired.angular >= 0);
	}
	else if (is_moving) {
		sent.direction.left  = (pwm_output >= 0) - (pwm_output<0);
		sent.direction.right = sent.direction.left;
	}

	xQueueOverwrite(raw_drive, &sent);
}
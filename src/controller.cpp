#include <Arduino.h>
#include "controller.h"
#include "pins.h"
#include "queue_interfaces.h"





// Task
TaskHandle_t controller_xHandle = NULL;

// Global Variables
int16_t pack_voltage_mv = 0;
const uint16_t motor_max_voltage_mv = 5400;

// PID Variables
Twist velocity_input;
Twist velocity_desired;
double pwm_output;

// PID Loops
PID pid_linear(&velocity_input.linear, &pwm_output, &velocity_desired.linear, 1.0, 0.01, 0.0, DIRECT);
PID pid_angular(&velocity_input.angular, &pwm_output, &velocity_desired.angular, 1.0, 0.01, 0.0, DIRECT);






void controller_setup() {
	// Getting PID Constants
	PID_Constants k;
	get_pid_constants(&k.linear.kp , &k.linear.ki , PID_ControlTarget::Linear );
	get_pid_constants(&k.angular.kp, &k.angular.ki, PID_ControlTarget::Angular);
	
	// PID Setup
	pid_linear. SetTunings(k.linear.kp , k.linear.ki , 0.0);
	pid_angular.SetTunings(k.angular.kp, k.angular.ki, 0.0);
	pid_linear. SetOutputLimits(-1023, 1023);
	pid_angular.SetOutputLimits(-1023, 1023);
	pid_linear. SetMode(MANUAL);
	pid_angular.SetMode(MANUAL);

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
		// Rangefinder
		// Measured Twist (Wheel Odometry)
		// Battery Voltage
		Battery_Voltage battery;
		xQueueReceive(battery_voltage, &battery, 0);
		pack_voltage_mv = battery.cell1_mv + battery.cell2_mv;
		// Serial.printf("cell1: %10d      cell2: %10d\n", battery.cell1_mv, battery.cell2_mv);	// Debug
		// vTaskDelay(pdMS_TO_TICKS(1000));
		
		// Update PID Constants
		PID_Update k;
		if (xQueueReceive(pid_update, &k, 0) == pdPASS) {
			if 		(k.target == PID_ControlTarget::Linear ) { pid_linear .SetTunings(k.kp, k.ki, 0.00); }
			else if (k.target == PID_ControlTarget::Angular) { pid_angular.SetTunings(k.kp, k.ki, 0.00); }
		}

		// Receive Desired Twist
		xQueueReceive(desired_twist, &velocity_desired, 0);

		// Update PID
		compute_pid_and_update_motors();
	}
}









// Function Definitions
void get_pid_constants(double *kp, double *ki, PID_ControlTarget target) {
	
	// Choosing Either Linear or Angular
	Preferences preferences;
	if		(target == PID_ControlTarget::Linear ) { preferences.begin("linear-pid" , false); }
	else if (target == PID_ControlTarget::Angular) { preferences.begin("angular-pid", false); }
	
	// Getting kp and ki
	if (preferences.isKey("kp") && preferences.isKey("ki")) {
		*kp = preferences.getDouble("kp");
		*ki = preferences.getDouble("ki");
	}
	else {	// Default Values
		*kp = 1.00;
		*ki = 0.01;
	}
	preferences.end();
}

void store_pid_constants(double kp, double ki, PID_ControlTarget target) {

	// Choosing Either Linear or Angular
	Preferences preferences;
	if		(target == PID_ControlTarget::Linear ) { preferences.begin("linear-pid" , true); }
	else if (target == PID_ControlTarget::Angular) { preferences.begin("angular-pid", true); }
	
	// Storing kp and ki
	preferences.putDouble("kp", kp);
	preferences.putDouble("ki", ki);
	preferences.end();
}





// Process Wrappers
void compute_pid_and_update_motors () {
	// Persistent Variables
	static bool rover_is_idle = true;
	const double EPSILON = 0.0001;

	// Determine State
	const bool is_turning = fabs(velocity_desired.angular) > EPSILON;
	const bool is_moving  = fabs(velocity_desired.linear)  > EPSILON;
	const bool is_idle = !is_turning && !is_moving;
	bool will_update_motors = false;
	const bool will_stop_motors = is_idle && !rover_is_idle;

	// Logic on which to Update
	if (is_idle) {
		pid_linear. SetMode(MANUAL);
		pid_angular.SetMode(MANUAL);
		pwm_output = 0;
	}
	else if (is_turning) {
		pid_linear. SetMode(MANUAL);
		pid_angular.SetMode(AUTOMATIC);
		will_update_motors = pid_angular.Compute();
	}
	else if (is_moving) {
		pid_linear. SetMode(AUTOMATIC);
		pid_angular.SetMode(MANUAL);
		will_update_motors = pid_linear.Compute();
	}
	rover_is_idle = is_idle;
	
	// Send Raw Drive
	if (will_update_motors || will_stop_motors) { update_motors(is_turning, is_moving); }
}


void update_motors(bool is_turning, bool is_moving) {
	Raw_Drive sent;
	const double pre_converted_pwm = (is_turning || is_moving) ? fabs(pwm_output) : 0;	// Stops when going idle
	sent.pwm = convert_to_slow_decay(pre_converted_pwm, pack_voltage_mv);

	if		(is_turning) {
		sent.direction.left  = (velocity_desired.angular >= 0) ? 1 : -1;
		sent.direction.right = sent.direction.left*(-1);
	}
	else if (is_moving) {
		sent.direction.left  = (velocity_desired.linear >= 0) ? 1 : -1;
		sent.direction.right = sent.direction.left;
	}
	else {
		sent.direction.left = 0;
		sent.direction.right = 0;
	}

	xQueueOverwrite(raw_drive, &sent);
}
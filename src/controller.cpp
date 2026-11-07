#include <Arduino.h>
#include "controller.h"
#include "queue_interfaces.h"
#include "pilot.h"


TaskHandle_t controller_xHandle = NULL;

// Global Variables
Rangefinder lidar;
Grabber arm;
Battery_Voltage battery;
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
	Serial.println("Controller Task Setup:");
	Serial.println("     Desc: PID loop and Twist command processor\n");

	// Setup Default Values
	lidar.distance 	 = 10000;		// Default of 10m
	battery.cell1_mv = 3800;		// Default of 3.8V
	battery.cell2_mv = 3800;		// Default of 3.8V
	arm.state = false;
	Serial.println("> Defaults initialized...");

	// Getting PID Constants
	PID_Constants k;
	get_pid_constants(&k.linear.kp, &k.linear.ki, PID_ControlTarget::Linear);
	get_pid_constants(&k.angular.kp, &k.angular.ki, PID_ControlTarget::Angular);
	Serial.println("> PID Constants loaded into memory...");
	
	// PID Setup
	pid_linear. SetTunings(k.linear.kp , k.linear.ki , 0.0);
	pid_angular.SetTunings(k.angular.kp, k.angular.ki, 0.0);
	pid_linear. SetOutputLimits(-1023, 1023);
	pid_angular.SetOutputLimits(-1023, 1023);
	pid_linear. SetMode(MANUAL);
	pid_angular.SetMode(MANUAL);
	Serial.println("> PID Loops initialized...");


	// Task Creation
	xTaskCreatePinnedToCore(
		controller_task,			// Task Function
		"Controller Task",			// Task name
		8192,						// Stack size
		NULL,						// Parameters
		1,							// Priority
		&controller_xHandle,		// Task Handle
		1							// Core 1: Time-Critical Code
	);
	Serial.println("> Controller Task created!\n\n");
}



void controller_task(void *parameter) {
	while(true) {
		// Read Low-Frequency Sensors
		xQueueReceive(rangefinder, &lidar, 0);
		xQueueReceive(grab, &arm, 0);
		xQueueReceive(battery_voltage, &battery, 0);
		pack_voltage_mv = battery.cell1_mv + battery.cell2_mv;

		// Battery Safety
		const uint16_t CELL_SAFETY_LIMIT = 3500; 
		if (battery.cell1_mv <= CELL_SAFETY_LIMIT) { emergency_stop_operation(1, battery.cell1_mv); break; }
		if (battery.cell2_mv <= CELL_SAFETY_LIMIT) { emergency_stop_operation(2, battery.cell2_mv); break; }

		// Serial.printf("cell1: %10d      cell2: %10d\n", battery.cell1_mv, battery.cell2_mv);	// Debug
		// vTaskDelay(pdMS_TO_TICKS(1000));
		
		// PID Constants
		PID_Update k;
		const bool pid_constants_were_updated = (xQueueReceive(pid_update, &k, 0) == pdPASS); 
		if (pid_constants_were_updated) {
			if 		(k.target == PID_ControlTarget::Linear ) { pid_linear .SetTunings(k.kp, k.ki, 0.00); }
			else if (k.target == PID_ControlTarget::Angular) { pid_angular.SetTunings(k.kp, k.ki, 0.00); }
		}

		// PID Control
		xQueueReceive(measured_twist, &velocity_input, 0);
		xQueueReceive(desired_twist, &velocity_desired, 0);
		if (pilot_state.timedCommand != TimedCommandType::Pwm) {
			compute_pid_and_update_motors();
		}

		// Send Telemetry
		Telemetry_Data sent;
		sent.battery		= battery;
		sent.grabber		= arm;
		sent.move			= velocity_input;
		sent.rangefinder	= lidar;
		xQueueOverwrite(telemetry_data, &sent);
	}
	vTaskDelete(NULL);
}









// Function Definitions
uint16_t convert_to_slow_decay(uint16_t original_10bit_pwm, uint16_t voltage_mv) {
	if (voltage_mv <= motor_max_voltage_mv) { return (1023 - original_10bit_pwm); }

	// PWM throttling for an overvoltaged motor
	const uint32_t denominator	= voltage_mv;
	const uint32_t numerator	= original_10bit_pwm * static_cast<uint32_t>(motor_max_voltage_mv);
	const uint32_t new_pwm		= (numerator + denominator / 2) / denominator;

	const uint16_t slow_decay_pwm = static_cast<uint16_t>(1023 - new_pwm);
	return slow_decay_pwm;
}

uint16_t convert_to_fast_decay(uint16_t original_10bit_pwm, uint16_t voltage_mv) {
	if (voltage_mv <= motor_max_voltage_mv) { return original_10bit_pwm; }

	// PWM throttling for an overvoltaged motor
	const uint32_t denominator	= voltage_mv;
	const uint32_t numerator	= original_10bit_pwm * static_cast<uint32_t>(motor_max_voltage_mv);
	const uint32_t new_pwm		= (numerator + denominator / 2) / denominator;

	const uint16_t fast_decay_pwm = static_cast<uint16_t>(new_pwm);
	return fast_decay_pwm;
}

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
void update_encoder_direction(Raw_Drive *sent) {
	if (xSemaphoreTake(encoder.modify, pdMS_TO_TICKS(10)) == pdPASS) {
		encoder.direction.right = sent->direction.right;
		encoder.direction.left  = sent->direction.left;
		xSemaphoreGive(encoder.modify);
	}
}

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
	// sent.pwm = convert_to_fast_decay(pre_converted_pwm, pack_voltage_mv);
	sent.pwm = pre_converted_pwm;

	if		(is_turning) {
		sent.direction.left  = (velocity_desired.angular >= 0) ? 1 : -1;
		sent.direction.right = sent.direction.left*(-1);
	}
	else if (is_moving) {
		sent.direction.left  = (velocity_desired.linear >= 0) ? 1 : -1;
		sent.direction.right = sent.direction.left;
	}
	else {
		sent.direction.left  = 0;
		sent.direction.right = 0;
	}

	update_encoder_direction(&sent);
	xQueueOverwrite(raw_drive, &sent);
}
#include <Arduino.h>
#include "controller.h"
#include "queue_interfaces.h"
#include "pilot.h"


TaskHandle_t controller_xHandle = NULL;

// Global Variables
Rangefinder lidar;
Grabber arm;
Battery_Voltage battery;
const uint16_t motor_max_voltage_mv = 5400;
const uint16_t MIN_PID_PWM = 800;

// PID Variables
Twist velocity_input;
Twist velocity_desired;
double pwm_output;
double gyro_straight_line_gain = 0.0;

// PID Loops
PID pid_linear (&velocity_input.linear , &pwm_output, &velocity_desired.linear,  1.0, 0.01, 0.0, DIRECT);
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
	get_pid_constants(&k.linear.kp, &k.linear.ki, &k.linear.kd, PID_ControlTarget::Linear);
	get_pid_constants(&k.angular.kp, &k.angular.ki, &k.angular.kd, PID_ControlTarget::Angular);
	gyro_straight_line_gain = pilot_state.cross_couple_constant.gain;
	Serial.println("> PID Constants loaded into memory...");
	
	// PID Setup
	pid_linear. SetTunings(k.linear.kp , k.linear.ki , k.linear.kd);
	pid_angular.SetTunings(k.angular.kp, k.angular.ki, k.angular.kd);
	pid_linear. SetOutputLimits(MIN_PID_PWM, 1023);
	pid_angular.SetOutputLimits(MIN_PID_PWM, 1023);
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
	Pwm_Request pwm_command{};
	while (true) {
		// Read Low-Frequency Sensors
		xQueueReceive(rangefinder, &lidar, 0);
		xQueueReceive(grab, &arm, 0);
		xQueueReceive(battery_voltage, &battery, 0);

		// Battery Safety
		const uint16_t CELL_SAFETY_LIMIT = 3500; 
		if (battery.cell1_mv <= CELL_SAFETY_LIMIT) { emergency_stop_operation(1, battery.cell1_mv); break; }
		if (battery.cell2_mv <= CELL_SAFETY_LIMIT) { emergency_stop_operation(2, battery.cell2_mv); break; }
		
		// Updating constants from tuning if available
			// PID Constants
		PID_Update k;
		const bool pid_constants_were_updated = (xQueueReceive(pid_update, &k, 0) == pdPASS); 
		if (pid_constants_were_updated) {
			if 		(k.target == PID_ControlTarget::Linear ) { pid_linear .SetTunings(k.kp, k.ki, k.kd); }
			else if (k.target == PID_ControlTarget::Angular) { pid_angular.SetTunings(k.kp, k.ki, k.kd); }
		}

			// Linear Motion Compensating Gyro Constant
		Cross_Coupling_Update gain_update;
		const bool gyro_constant_was_updated = (xQueueReceive(cross_coupling, &gain_update, 0) == pdPASS);
		if (gyro_constant_was_updated) { gyro_straight_line_gain = gain_update.gain; }


		// Control Commands (PID measured + desired | PWM Request)
			// Receiving
		const bool gyro_sample_updated = (xQueueReceive(measured_twist, &velocity_input, 0) == pdPASS);
		const bool pwm_command_updated = (xQueueReceive(pwm_request, &pwm_command, 0) == pdPASS);
		xQueueReceive(desired_twist, &velocity_desired, 0);


			// Logic Constants
		const auto velocity_control	  = [&]() { return true; };
		const auto manual_pwm_control = [&]() { return (pilot_state.timedCommand == TimedCommandType::Pwm); };
		const auto manual_pwm_stop    = [&]() { return 
			(pwm_command_updated) 						&& (pwm_command.pwm == 0) 				&&
			(pwm_command.direction.left == 0)	 		&& (pwm_command.direction.right == 0)	&&
			(fabs(velocity_desired.linear) <= EPSILON)	&& (fabs(velocity_desired.angular) <= EPSILON);
		};

			// Type of Control Command
		if 		( manual_pwm_control() ) 	{ if (pwm_command_updated || gyro_sample_updated) { update_pwm_request(pwm_command); } }
		else if ( manual_pwm_stop   () ) 	{ update_motors(false, false); }
		else if	( velocity_control  () )	{ compute_pid_and_update_motors(gyro_sample_updated); }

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
double get_cross_couple_constant() {
	double result;
	Preferences preferences;
	preferences.begin("cross-couple", true);
	if (preferences.isKey("k")) { result = preferences.getDouble("k"); }
	else						{ result = 0.0; }
	preferences.end();
	return result;
}

void store_cross_couple_constant(double k) {
	Preferences preferences;
	preferences.begin("cross-couple", false);
	preferences.putDouble("k", k);
	preferences.end();
}

void get_pid_constants(double *kp, double *ki, double *kd, PID_ControlTarget target) {
	
	// Choosing Either Linear or Angular
	Preferences preferences;
	if		(target == PID_ControlTarget::Linear ) { preferences.begin("linear-pid" , false); }
	else if (target == PID_ControlTarget::Angular) { preferences.begin("angular-pid", false); }
	
	// Getting kp and ki
	if (preferences.isKey("kp") && preferences.isKey("ki") && preferences.isKey("kd")) {
		*kp = preferences.getDouble("kp");
		*ki = preferences.getDouble("ki");
		*kd = preferences.getDouble("kd");
	}
	else {	// Default Values
		*kp = 1.00;
		*ki = 0.01;
		*kd = 0.0;
	}
	preferences.end();
}

void store_pid_constants(double kp, double ki, double kd, PID_ControlTarget target) {

	// Choosing Either Linear or Angular
	Preferences preferences;
	if		(target == PID_ControlTarget::Linear ) { preferences.begin("linear-pid" , false); }
	else if (target == PID_ControlTarget::Angular) { preferences.begin("angular-pid", false); }
	
	// Storing kp and ki
	preferences.putDouble("kp", kp);
	preferences.putDouble("ki", ki);
	preferences.putDouble("kd", kd);
	preferences.end();
}







// Process Wrappers
void compute_pid_and_update_motors(bool gyro_sample_updated) {
	// Persistent Variables
	static bool rover_is_idle = true;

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
		pwm_output = 0.0;
	}
	else if (is_turning) {
		pid_linear. SetMode(MANUAL);
		pid_angular.SetMode(AUTOMATIC);
		will_update_motors = pid_angular.Compute();
	}
	else if (is_moving) {
		pid_linear. SetMode(AUTOMATIC);
		pid_angular.SetMode(MANUAL);
		will_update_motors = (pid_linear.Compute() || gyro_sample_updated);
	}
	rover_is_idle = is_idle;
	
	// Send Raw Drive
	if (will_update_motors || will_stop_motors) { update_motors(is_turning, is_moving); }
}


void update_motors(bool is_turning, bool is_moving) {
	Raw_Drive sent{};
	const double pre_converted_pwm = (is_turning || is_moving) ? pwm_output : 0.0;

	// Determine Direction and PWM Magnitude
	if		(is_turning) {
		// Direction
		sent.direction.left  = (velocity_desired.angular >= 0) ? 1 : -1;
		sent.direction.right = sent.direction.left*(-1);
		// Speed
		sent.left_pwm  = clamp_motor_pwm(pre_converted_pwm);
		sent.right_pwm = clamp_motor_pwm(pre_converted_pwm);
	}
	else if (is_moving) {
		// Direction
		sent.direction.left  = (velocity_desired.linear >= 0) ? 1 : -1;
		sent.direction.right = sent.direction.left;
		// Speed
		apply_gyro_straight_line(sent, pre_converted_pwm, velocity_input.angular);
	}
	else {
		sent.direction.left  = 0;
		sent.direction.right = 0;
	}

	// Send PWM to Motors
	xQueueOverwrite(raw_drive, &sent);
}



// Linear Motion Straightening
uint16_t clamp_motor_pwm(double value) {
	if (value <= 0.0)	 { return 0;    }
	if (value >= 1023.0) { return 1023; }
	return static_cast<uint16_t>(value);
}

void apply_gyro_straight_line(Raw_Drive &command, double base_pwm, double angular_velocity) {
	if (base_pwm <= EPSILON) {
		command.left_pwm = 0;
		command.right_pwm = 0;
		return;
	}

	// Calculation
	// const uint8_t direction = command.direction.left;
	const double correction = gyro_straight_line_gain * angular_velocity;
	command.left_pwm  = clamp_motor_pwm(base_pwm - correction);
	command.right_pwm = clamp_motor_pwm(base_pwm + correction);
}

void update_pwm_request(Pwm_Request &request) {

	Raw_Drive command{};
	command.direction.left  = request.direction.left;
	command.direction.right = request.direction.right;
	const bool is_linear = (request.direction.left != 0) && (request.direction.left == request.direction.right);

	// Determine if Linear or Angular Motion
	if (is_linear) { apply_gyro_straight_line(command, request.pwm, velocity_input.angular); }
	else {
		command.left_pwm  = clamp_motor_pwm(request.pwm);
		command.right_pwm = clamp_motor_pwm(request.pwm);
	}

	// Send Filtered Drive
	xQueueOverwrite(raw_drive, &command);
}
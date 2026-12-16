#include <Arduino.h>
#include "controller.h"
#include "queue_interfaces.h"
#include "pilot.h"
#include "odometry.h"


TaskHandle_t controller_xHandle = NULL;

// Global Variables
Rangefinder lidar;
Grabber arm;
Battery_Voltage battery;
const uint16_t motor_max_voltage_mv = 5400;

// PID Variables
Twist velocity_input;
Twist velocity_desired;
double pwm_output;
double accumulated_yaw = 0.0;
double yaw_correction_output = 0.0;
double yaw_setpoint = 0.0;

// Feedforward constants (Custom)
Feedforward_Constants linear_ff;
Feedforward_Constants angular_ff;

// PID Loops
PID pid_linear (&velocity_input.linear , &pwm_output, &velocity_desired.linear,  1.0, 0.01, 0.0, DIRECT);
PID pid_angular(&velocity_input.angular, &pwm_output, &velocity_desired.angular, 1.0, 0.01, 0.0, DIRECT);
PID pid_yaw    (&accumulated_yaw, &yaw_correction_output, &yaw_setpoint, 1.0, 0.01, 0.0, DIRECT);








void controller_setup() {
	Serial.println("Controller Task Setup:");
	Serial.println("     Desc: PID loop and Twist command processor\n");

	// Setup Default Values
	lidar.distance 	 = 10000;		// Default of 10m
	battery.cell1_mv = 3800;		// Default of 3.8V
	battery.cell2_mv = 3800;		// Default of 3.8V
	arm = { false, false };
	Serial.println("> Defaults initialized...");

	// Getting PID Constants
	PID_Constants k;
	get_pid_constants(&k.linear.kp, &k.linear.ki, &k.linear.kd, PID_ControlTarget::Linear, &k.linear.kvf, &k.linear.ksf);
	get_pid_constants(&k.angular.kp, &k.angular.ki, &k.angular.kd, PID_ControlTarget::Angular, &k.angular.kvf, &k.angular.ksf);
	get_pid_constants(&k.yaw.kp, &k.yaw.ki, &k.yaw.kd, PID_ControlTarget::Yaw);
	linear_ff. kvf = k.linear. kvf;
	linear_ff. ksf = k.linear. ksf;
	angular_ff.kvf = k.angular.kvf;
	angular_ff.ksf = k.angular.ksf;
	Serial.println("> PID Constants loaded into memory...");
	
	// PID Setup
	pid_linear. SetTunings(k.linear.kp , k.linear.ki , k.linear.kd);
	pid_angular.SetTunings(k.angular.kp, k.angular.ki, k.angular.kd);
	pid_yaw.SetTunings(k.yaw.kp, k.yaw.ki, k.yaw.kd);
	pid_linear. SetOutputLimits(-1023, 1023);
	pid_angular.SetOutputLimits(-1023, 1023);
	pid_yaw.SetOutputLimits(-1023, 1023);
	pid_linear. SetMode(MANUAL);
	pid_angular.SetMode(MANUAL);
	pid_yaw.SetMode(MANUAL);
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
		xQueuePeek(grab, &arm, 0);
		xQueueReceive(battery_voltage, &battery, 0);

		// Battery Safety
		const uint16_t CELL_SAFETY_LIMIT = 3500; 
		if (battery.cell1_mv <= CELL_SAFETY_LIMIT) { emergency_stop_operation(1, battery.cell1_mv); break; }
		if (battery.cell2_mv <= CELL_SAFETY_LIMIT) { emergency_stop_operation(2, battery.cell2_mv); break; }
		
		// Updating PID Constants if available
		PID_Update k;
		const bool pid_constants_were_updated = (xQueueReceive(pid_update, &k, 0) == pdPASS); 
		if (pid_constants_were_updated) {
			if 		(k.target == PID_ControlTarget::Linear ) { pid_linear.SetTunings(k.kp, k.ki, k.kd);  linear_ff.kvf = k.kvf;  linear_ff.ksf = k.ksf;  }
			else if (k.target == PID_ControlTarget::Angular) { pid_angular.SetTunings(k.kp, k.ki, k.kd); angular_ff.ksf = k.kvf; angular_ff.ksf = k.ksf; }
			else if (k.target == PID_ControlTarget::Yaw)	 { pid_yaw.SetTunings(k.kp, k.ki, k.kd); }
		}


		// Control Commands (PID measured + desired | PWM Request)
			// Receiving
		const bool gyro_sample_updated		= (xQueueReceive(measured_twist, &velocity_input, 0) == pdPASS);
		const bool pwm_command_updated		= (xQueueReceive(pwm_request, &pwm_command, 0) == pdPASS);
		const bool desired_command_updated	= (xQueueReceive(desired_twist, &velocity_desired, 0) == pdPASS);

			// Logic Constants
		const auto velocity_control	  = [&]() { return true; };
		const auto manual_pwm_control = [&]() { return (pilot_state.timedCommand == TimedCommandType::Pwm); };
		const auto manual_pwm_stop    = [&]() { return 
			(pwm_command_updated) 						&& (pwm_command.pwm == 0) 				&&
			(pwm_command.direction.left == 0)	 		&& (pwm_command.direction.right == 0)	&&
			(fabs(velocity_desired.linear) <= EPSILON)	&& (fabs(velocity_desired.angular) <= EPSILON);
		};

			// Yaw Correction
		const bool is_not_idle					= (pwm_command.pwm > 0) 					&& (pwm_command.direction.left != 0) 	&& (pwm_command.direction.left == pwm_command.direction.right);
		const bool is_linear_pwm_motion			= manual_pwm_control()						&& is_not_idle;
		const bool is_not_angular_motion		= (fabs(velocity_desired.linear) > EPSILON) && (fabs(velocity_desired.angular) <= EPSILON);
		const bool is_linear_velocity_motion	= !manual_pwm_control() 					&& is_not_angular_motion;
		const bool is_linear_motion				= is_linear_pwm_motion 	|| is_linear_velocity_motion;
		const bool command_updated				= manual_pwm_control() ? pwm_command_updated : desired_command_updated;
		update_yaw_correction_pid(is_linear_motion, command_updated, gyro_sample_updated);

		// Sample only fresh odometry values for web-started timed PID commands.
		if (gyro_sample_updated) {
			if (pilot_state.timedCommand == TimedCommandType::LinearVelocity) {
				record_pid_sample(PID_ControlTarget::Linear, velocity_input.linear);
			} else if (pilot_state.timedCommand == TimedCommandType::AngularVelocity) {
				record_pid_sample(PID_ControlTarget::Angular, velocity_input.angular);
			} else if (pilot_state.timedCommand == TimedCommandType::Pwm) {
				record_pid_sample(PID_ControlTarget::Yaw, accumulated_yaw);
			}
		}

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

		// Avoid monopolizing Core 1 while waiting for the next control update.
		vTaskDelay(1);
	}
	vTaskDelete(NULL);
}









// Function Definitions
void get_pid_constants(double *kp, double *ki, double *kd, PID_ControlTarget target, double *kvf, double *ksf) {
	
	// Choosing the PID preference namespace
	Preferences preferences;
	if		(target == PID_ControlTarget::Linear ) { preferences.begin("linear-pid" , false); }
	else if (target == PID_ControlTarget::Angular) { preferences.begin("angular-pid", false); }
	else if (target == PID_ControlTarget::Yaw    ) { preferences.begin("yaw-pid", false); }
	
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

	// Feedforward
	if (kvf != nullptr) {
		if (preferences.isKey("kvf"))	{ *kvf = preferences.getDouble("kvf"); }
		else							{ *kvf = 0.0; }
	}
	if (ksf != nullptr) {
		if (preferences.isKey("ksf"))	{ *ksf = preferences.getDouble("ksf"); }
		else							{ *ksf = 0.0; }
	}
	preferences.end();
}

void store_pid_constants(double kp, double ki, double kd, PID_ControlTarget target, double kvf, double ksf) {

	// Choosing the PID preference namespace
	Preferences preferences;
	const char *target_string = nullptr;
	switch (target) {
		case 		PID_ControlTarget::Linear:	target_string = "linear-pid";		break;
		case 		PID_ControlTarget::Angular:	target_string = "angular-pid";		break;
		case 		PID_ControlTarget::Yaw:		target_string = "yaw-pid";			break;
		default:	return;
	}
	preferences.begin(target_string, false);
	
	// Storing PID Constants
	preferences.putDouble("kp", kp);
	preferences.putDouble("ki", ki);
	preferences.putDouble("kd", kd);

	// Storing Feedforward Constants
	if (target != PID_ControlTarget::Yaw) {
		preferences.putDouble("kvf", kvf);
		preferences.putDouble("ksf", ksf);
	}
	preferences.end();
}







// Process Wrappers
void update_yaw_correction_pid(bool is_linear_motion, bool command_updated, bool gyro_sample_updated) {
	static bool yaw_tracking_active = false;
	static uint32_t last_yaw_sample_ms = 0;

	if (!is_linear_motion) {
		pid_yaw.SetMode(MANUAL);
		accumulated_yaw = 0.0;
		yaw_correction_output = 0.0;
		last_yaw_sample_ms = millis();
		yaw_tracking_active = false;
		return;
	}

	const bool start_yaw_tracking = !yaw_tracking_active || command_updated;
	if (start_yaw_tracking) {
		accumulated_yaw = 0.0;
		yaw_correction_output = 0.0;
		pid_yaw.SetMode(MANUAL);
		pid_yaw.SetMode(AUTOMATIC);
		last_yaw_sample_ms = millis();
	}
	if (gyro_sample_updated) {
		const uint32_t now = millis();
		if (!start_yaw_tracking) {
			const uint32_t elapsed_ms = now - last_yaw_sample_ms;
			accumulated_yaw += velocity_input.angular * (elapsed_ms / 1000.0);
		}
		last_yaw_sample_ms = now;
	}
	yaw_tracking_active = true;
	pid_yaw.Compute();
}

void compute_pid_and_update_motors(bool gyro_sample_updated) {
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
	double desired_direction;
	double velocity_feedforward_output;
	double static_feedforward_output;
	double pre_converted_pwm;

	// Adding Feedforward to PWM Output
	if		(is_turning) {
		desired_direction 			= (velocity_desired.angular >= 0) ? 1.0 : -1.0;
		velocity_feedforward_output	= angular_ff.kvf * velocity_desired.angular;
		static_feedforward_output	= angular_ff.ksf;
		pre_converted_pwm			= ((pwm_output + velocity_feedforward_output) * desired_direction) + static_feedforward_output;
	}
	else if (is_moving) {
		desired_direction			= (velocity_desired.linear >= 0) ? 1.0 : -1.0;
		velocity_feedforward_output = linear_ff.kvf * velocity_desired.linear;
		static_feedforward_output	= linear_ff.ksf;
		pre_converted_pwm			= ((pwm_output + velocity_feedforward_output) * desired_direction) + static_feedforward_output;
	}
	else { pre_converted_pwm = 0.0; }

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
		const double direction = (velocity_desired.linear >= 0) ? 1.0 : -1.0;
		const double directed_yaw_correction = yaw_correction_output * direction;
		sent.left_pwm  = clamp_motor_pwm(pre_converted_pwm + directed_yaw_correction);
		sent.right_pwm = clamp_motor_pwm(pre_converted_pwm - directed_yaw_correction);
	}
	else {
		sent.direction.left  = 0;
		sent.direction.right = 0;
	}

	// Send PWM to Motors
	xQueueOverwrite(raw_drive, &sent);
}



uint16_t clamp_motor_pwm(double value) {
	if (value <= 0.0)	 { return 0;    }
	if (value >= 1023.0) { return 1023; }
	return static_cast<uint16_t>(value);
}

void update_pwm_request(Pwm_Request &request) {

	Raw_Drive command{};
	command.direction.left  = request.direction.left;
	command.direction.right = request.direction.right;
	const bool is_linear_motion =
		(request.direction.left != 0) &&
		(request.direction.left == request.direction.right) &&
		(request.pwm > 0);
	const double directed_yaw_correction = is_linear_motion
		? yaw_correction_output * request.direction.left
		: 0.0;
	command.left_pwm  = clamp_motor_pwm(request.pwm + directed_yaw_correction);
	command.right_pwm = clamp_motor_pwm(request.pwm - directed_yaw_correction);

	// Send Filtered Drive
	xQueueOverwrite(raw_drive, &command);
}
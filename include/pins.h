#pragma once

// Motors
const int MOT_R_0_PIN	= 32;			const int MOT_R_0_CHANNEL = 4;
const int MOT_R_1_PIN	= 33;			const int MOT_R_1_CHANNEL = 5;
const int MOT_L_0_PIN	= 25;			const int MOT_L_0_CHANNEL = 6;
const int MOT_L_1_PIN	= 26;			const int MOT_L_1_CHANNEL = 7;

// Motor Encoder
const int MOT_R_ENCODER = 39;
const int MOT_L_ENCODER = 36;

// Grabber
const int ELECTROMAG_PIN = 19;
const int SERVO_PIN		 = 18;

// Serial1: Raspberry Pi 4
const int SERIAL1_TX_PIN = 27;
const int SERIAL1_RX_PIN = 14;

// Serial2: Battery Failsafe
const int SERIAL2_TX_PIN = -1;  // Disables
const int SERIAL2_RX_PIN = 34;
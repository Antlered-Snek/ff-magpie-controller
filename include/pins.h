#pragma once

#include <Arduino.h>




// Serial1: Raspberry Pi 4
const int SERIAL1_TX_PIN = 27;
const int SERIAL1_RX_PIN = 24;

// Serial2: Battery Failsafe
const int SERIAL2_TX_PIN = -1;  // Disables
const int SERIAL2_RX_PIN = 34;
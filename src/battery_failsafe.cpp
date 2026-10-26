#include <Arduino.h>
#include "battery_failsafe.h"
#include "pins.h"
#include "queue_interfaces.h"


TaskHandle_t batteryFailsafe_xHandle = NULL;

void batteryFailsafe_setup() {
	// Serial2 Setup
	Serial2.begin(9600, SERIAL_8N1, SERIAL2_RX_PIN, SERIAL1_TX_PIN);
	Serial2.setTimeout(20);

	// Task Creation
	xTaskCreatePinnedToCore(
		batteryFailsafe_task,		// Task Name
		"Battery Failsafe Task",	// Task name
		4096,						// Stack size
		NULL,						// Parameters
		1,							// Priority
		&batteryFailsafe_xHandle,	// Task Handle
		0							// Core 0: Sensor Collection
	);
}

void batteryFailsafe_task(void *parameter) {
	uint8_t battery_msg[SERIAL2_MSG_SIZE];

	while (true) {
        // Blocks task until there's someting in the Serial Buffer. The read data is put into battery_msg
		int length = Serial2.readBytes(battery_msg, SERIAL2_MSG_SIZE);
		if (length == SERIAL2_MSG_SIZE) {
			// Safety check
			const bool message_is_valid = (battery_msg[0] == 0xAA) and (battery_msg[1] == 0x55); 
			if (!message_is_valid) { break; }	// Reset if data is corrupted

			// Processing (Low-Byte then High-Byte)
			Battery_Voltage sent;
			sent.cell1_mv = (battery_msg[2] << 8) + battery_msg[3];
			sent.cell2_mv = (battery_msg[4] << 8) + battery_msg[5];

			// Send to "battery_voltage" Queue
			xQueueOverwrite(battery_voltage, &sent);
		}
    }
    
}
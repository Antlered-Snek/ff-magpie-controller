#include <Arduino.h>
#include "battery_failsafe.h"
#include "pins.h"
#include "queue_interfaces.h"


TaskHandle_t batteryFailsafe_xHandle = NULL;

void batteryFailsafe_setup() {
	Serial.println("Battery Failsafe Setup:");
	Serial.println("     Desc: battery voltage monitor\n");

	// Serial2 Setup
	Serial2.begin(9600, SERIAL_8N1, SERIAL2_RX_PIN, SERIAL2_TX_PIN);
	Serial2.setTimeout(20);
	Serial.println("> Serial2 initialized...");

	// Task Creation
	xTaskCreatePinnedToCore(
		batteryFailsafe_task,		// Task Name
		"Battery Failsafe Task",	// Task name
		4096,						// Stack size
		NULL,						// Parameters
		1,							// Priority
		&batteryFailsafe_xHandle,	// Task Handle
		0							// Core 0: Auxiliary Sensor Collection
	);
	Serial.println("> Battery Failsafe Task created!");
}

void batteryFailsafe_task(void *parameter) {
	uint8_t battery_msg[SERIAL2_MSG_SIZE];

	while (true) {
        // Blocks task until there's something in the Serial Buffer. The read data is put into battery_msg
		int length = Serial2.readBytes(battery_msg, SERIAL2_MSG_SIZE);
		if (length == SERIAL2_MSG_SIZE) {
			// Safety check
			const bool message_is_valid = (battery_msg[0] == 0xAA) and (battery_msg[1] == 0x55); 
			if (!message_is_valid) {
				Serial.print("Bit 0 : ");	Serial.println(battery_msg[0]);
				Serial.print("Bit 1 : ");	Serial.println(battery_msg[0]);
				Serial.print("Bit 2 : ");	Serial.println(battery_msg[0]);
				Serial.print("Bit 3 : ");	Serial.println(battery_msg[0]);
				Serial.print("Bit 4 : ");	Serial.println(battery_msg[0]);
				Serial.print("Bit 5 : ");	Serial.println(battery_msg[0]);

				continue;
			}	// Reset if data is corrupted

			// Processing (Low-Byte then High-Byte)
			Battery_Voltage sent;
			sent.cell1_mv = static_cast<uint16_t>(battery_msg[2] | (battery_msg[3] << 8));
            sent.cell2_mv = static_cast<uint16_t>(battery_msg[4] | (battery_msg[5] << 8));

			// Send to "battery_voltage" Queue
			xQueueOverwrite(battery_voltage, &sent);
		}
    }
    
}
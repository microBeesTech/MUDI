/*
 * mudi_api.c
 *
 *  Created on: 25/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

void mudi_api_parse_message(uint8_t* data, size_t data_len) {
	if (data_len > 5) {
		//Check identity request (Manufacturer codes)
		if ((data[0] == SYSEXCL_MANUF1) && (data[1] == SYSEXCL_MANUF2)
				&& (data[2] == SYSEXCL_MANUF3)) {
			//Checking for device and model...
			if ((data[3] == SYSEXCL_DEVICE) && (data[4] == SYSEXCL_MODEL)) {
				switch (data[5]) {
				case (SYSEXCL_MUDI_API_BYTE): {
					//Process MUDI SYSEX command
					break;
				}
				default: {
					//TODO Pass the SYSEX message to the board manager...
					break;
				}
				}
			} else {
				//Not a valid device ID and/or model
			}
		} else {
			//Not a valid manufacturer code...
		}
	} else {
		//Not a valid sysex length message..
	}
}

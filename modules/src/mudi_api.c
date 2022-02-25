/*
 * mudi_api.c
 *
 *  Created on: 25/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

void (*api_cb_ptr)(uint8_t*, size_t);
extern mudi_config_t * config_ptr;

void mudi_api_init(void (*ptr)(uint8_t*, size_t)) {
	api_cb_ptr = ptr;
}

void mudi_api_parse_message(uint8_t* data, size_t data_len) {
	if (data_len > 5) {
		//Check identity request (Manufacturer codes)
		if ((data[0] == SYSEXCL_MANUF1) && (data[1] == SYSEXCL_MANUF2) && (data[2] == SYSEXCL_MANUF3)) {
			//Checking for device and model...
			if ((data[3] == SYSEXCL_DEVID) && (data[4] == SYSEXCL_DEVMODEL)) {
				switch (data[5]) {
				case (SYSEXCL_MUDI_API_BYTE): {
					//Process MUDI SYSEX command
					switch (data[6]) {
					case (0x00): {
						//Debug ON/OFF command
						if (data_len > 6) {
							config_ptr->debug.active = data[7];
							mudi_midi_usb_send_sysexclusive(1, &data[5], 1); //send ack
						}
						break;
					}
					case (0x01): {
#if defined(MUDI_USE_CV) && MUDI_USE_CV == TRUE
						//CV Test
						if (data_len == 10) {
							if(data[7] == 0x01) {
								config_ptr->mudi_play_status.stats.playing_notes_count = 1;
								mudi_cv_set_pitch_value(data[8]);
								mudi_cv_set_mod_value(data[9]); //Use Velocity to drive MOD out
							} else {
								config_ptr->mudi_play_status.stats.playing_notes_count = 0;
							}

							mudi_midi_usb_send_sysexclusive(1, &data[5], 1); //send ack
						}
#endif
						break;
					}
					}
					break;
				}
				default: {
					//Pass the SYSEX message to the board manager...
					api_cb_ptr(data, data_len);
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

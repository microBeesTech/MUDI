/*
 * mudi_midi_serial.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_MIDI_SERIAL_H_
#define MUDI_MODULES_INCLUDE_MUDI_MIDI_SERIAL_H_

typedef struct {
	uint8_t recv_char_counter;
	uint8_t serial_message[MUDI_MIDI_USB_SYSEX_MAX_LEN];
	size_t serial_message_len;
} midi_serial_play_t;

void mudi_midi_serial_init(SerialDriver* sd);
void mudi_midi_serial_start(void);
void mudi_midi_serial_send(mudi_message_t *msg);
void mudi_midi_serial_send_sysex(mudi_message_t *msg);

void mudi_midi_serial_send_mmc(uint8_t command);

#endif /* MUDI_MODULES_INCLUDE_MUDI_MIDI_SERIAL_H_ */

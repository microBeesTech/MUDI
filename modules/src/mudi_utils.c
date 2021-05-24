/*
 * mudi_utils.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

uint8_t mudi_utils_get_midi_message_length(uint8_t status) {
	switch ((status & 0xF0)) {
	case (0xC0):
		//Program Change
		return 2;
		break;
	case (0xD0):
		//Channel Pressure (After-touch)
		return 2;
		break;
	case (0xF0):
		if ((status & 0x08)) {
			//System Real-Time Messages
			return 1;
		} else {
			//System Common Messages (SYSEX)
			return 0;
		}
		break;
	default:
		return 3;
		break;
	}
}

uint8_t mudi_utils_is_note_on_or_off(uint8_t status, uint8_t velocity) {
	if (mudi_utils_is_note_on(status, velocity)
			|| mudi_utils_is_note_off(status, velocity)) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_is_note_on(uint8_t status, uint8_t velocity) {
	if (((status & 0xF0) == MIDI_NOTE_ON) && (velocity != 0)) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_is_note_off(uint8_t status, uint8_t velocity) {
	if (((status & 0xF0) == MIDI_NOTE_OFF)
			|| (((status & 0xF0) == MIDI_NOTE_ON) && (velocity == 0))) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_is_channel_voice_or_mode_message(uint8_t status) {
	if ((status & 0xF0) < 0xF0) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_is_sysex_message(uint8_t status) {
	if (status == 0xF0) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_data_to_sysex(uint8_t *data, uint8_t *sysex, uint8_t len) {
	uint8_t retlen = 0;
	uint8_t cnt;
	uint8_t cnt7 = 0;

	sysex[0] = 0;

	for (cnt = 0; cnt < len; cnt++) {
		uint8_t c = data[cnt] & 0x7F;
		uint8_t msb = data[cnt] >> 7;
		sysex[0] |= msb << cnt7;
		sysex[1 + cnt7] = c;

		if (cnt7++ == 6) {
			sysex += 8;
			retlen += 8;
			sysex[0] = 0;
			cnt7 = 0;
		}
	}
	return retlen + cnt7 + (cnt7 != 0 ? 1 : 0);
}

uint8_t mudi_utils_sysex_to_data(uint8_t *sysex, uint8_t *data, uint8_t len) {
	uint8_t cnt;
	uint8_t cnt2 = 0;
	uint8_t bits = 0;
	for (cnt = 0; cnt < len; cnt++) {
		if ((cnt % 8) == 0) {
			bits = sysex[cnt];
		} else {
			data[cnt2++] = sysex[cnt] | ((bits & 1) << 7);
			bits >>= 1;
		}
	}
	return cnt2;
}

systime_t mudi_utils_get_time_delta(systime_t start, systime_t end) {
	if (start <= end) {
		return (end - start);
	} else {
		return ((0xFFFFFFFF - start) + start);
	}
}

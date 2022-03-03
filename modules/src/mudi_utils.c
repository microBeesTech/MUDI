/*
 * mudi_utils.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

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
	if (mudi_utils_is_note_on(status, velocity) || mudi_utils_is_note_off(status, velocity)) {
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
	if (((status & 0xF0) == MIDI_NOTE_OFF) || (((status & 0xF0) == MIDI_NOTE_ON) && (velocity == 0))) {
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

uint8_t mudi_utils_is_control_change_message(uint8_t status) {
	if ((status & 0xF0) == 0xB0) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_is_for_me(uint8_t status, uint8_t midi_channel) {
	if ((status & 0x0F) == midi_channel) {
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

uint8_t mudi_utils_US2VelocityByte(time_usecs_t us_tm) {
	uint8_t velocity = 0;
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	if (us_tm < KEY_STROKE_MIN_TIME_US) {
		velocity = MAX_VELOCITY_VALUE;
	} else if (us_tm > KEY_STROKE_MAX_TIME_US) {
		velocity = MIN_VELOCITY_VALUE;
	} else {
		//From 2,5 and 400 ms
		uint16_t x = us_tm / 1000;

		//LINEAR (0-4), LOG(5-9), ANTILOG(10-14)
		uint16_t xpoints[15] = {0, 25, 100, 130, 400, 0, 34, 115, 150, 400, 0,
			14, 48, 75, 400};
		uint16_t ypoints[15] = {127, 40, 12, 10, 0, 127, 42, 16, 10, 0, 127,
			32, 18, 10, 0};

		uint16_t x1, x2, y1, y2;
		uint8_t offset = 0;

		switch (config_ptr->keybed_config.velocity_curve) {
			case (VELOCITY_CURVE_LOG):
			offset = 5;
			break;
			case (VELOCITY_CURVE_ANTILOG):
			offset = 10;
			break;
			default:
			// (VELOCITY_CURVE_LINEAR)
			offset = 0;
			break;
		}

		if (x <= xpoints[offset + 1]) {
			x1 = xpoints[offset];
			x2 = xpoints[offset + 1];
			y1 = ypoints[offset];
			y2 = ypoints[offset + 1];
		} else if (x <= xpoints[offset + 2]) {
			x1 = xpoints[offset + 1];
			x2 = xpoints[offset + 2];
			y1 = ypoints[offset + 1];
			y2 = ypoints[offset + 2];
		} else if (x <= xpoints[offset + 3]) {
			x1 = xpoints[offset + 2];
			x2 = xpoints[offset + 3];
			y1 = ypoints[offset + 2];
			y2 = ypoints[offset + 3];
		} else {
			x1 = xpoints[offset + 3];
			x2 = xpoints[offset + 4];
			y1 = ypoints[offset + 3];
			y2 = ypoints[offset + 4];
		}

		velocity = ((((float) (x - x1)) / ((float) (x2 - x1)))
				* ((float) (y2 - y1))) + y1;
	}
#endif
	return velocity;
}

char * mudi_utils_number_to_char_array(int number) {
	char *numberArray = calloc(11, sizeof(char));

	if (number > 0) {
		int n = log10(number) + 1;
		int i;
		for (i = n - 1; i >= 0; --i, number /= 10) {
			numberArray[i] = (number % 10) + '0';
		}
	} else {
		numberArray[0] = '0';
	}
	return numberArray;
}

uint8_t mudi_utils_is_sequencer_playing_in_transposition_mode() {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE

	uint8_t cond1 = config_ptr->machine_status == ME_MODE_SEQUENCER;
	uint8_t cond2 = config_ptr->transport_play.status == MT_STATUS_PLAY;
	uint8_t cond3 = config_ptr->keybed_function == ME_KEYBED_FUNCTION_TRANSPOSE;
	uint8_t cond4 = config_ptr->recording;
	if (cond1 && cond2 && cond3 && !cond4) {
		return 1;
	} else {
		return 0;
	}
#else
	return 0;
#endif
}

uint8_t mudi_utils_is_arpeggiator_playing() {
#if defined(MUDI_USE_TRANSPORT) && MUDI_USE_TRANSPORT == TRUE
	uint8_t cond1 = config_ptr->machine_status == ME_MODE_ARPEGGIATOR;
	uint8_t cond2 = config_ptr->transport_play.status == MT_STATUS_PLAY;
	if (cond1 && cond2) {
		return 1;
	} else {
		return 0;
	}
#else
	return 0;
#endif
}

/*
 * mudi_utils.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

static const uint32_t crc32_table[] = { 0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3, 0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988, 0x09b64c2b,
		0x7eb17cbd, 0xe7b82d07, 0x90bf1d91, 0x1db71064, 0x6ab020f2, 0xf3b97148, 0x84be41de, 0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7, 0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f,
		0x63066cd9, 0xfa0f3d63, 0x8d080df5, 0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172, 0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b, 0x35b5a8fa, 0x42b2986c, 0xdbbbc9d6, 0xacbcf940, 0x32d86ce3,
		0x45df5c75, 0xdcd60dcf, 0xabd13d59, 0x26d930ac, 0x51de003a, 0xc8d75180, 0xbfd06116, 0x21b4f4b5, 0x56b3c423, 0xcfba9599, 0xb8bda50f, 0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924, 0x2f6f7c87,
		0x58684c11, 0xc1611dab, 0xb6662d3d, 0x76dc4190, 0x01db7106, 0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433, 0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818, 0x7f6a0dbb,
		0x086d3d2d, 0x91646c97, 0xe6635c01, 0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e, 0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457, 0x65b0d9c6, 0x12b7e950, 0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf,
		0x15da2d49, 0x8cd37cf3, 0xfbd44c65, 0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2, 0x4adfa541, 0x3dd895d7, 0xa4d1c46d, 0xd3d6f4fb, 0x4369e96a, 0x346ed9fc, 0xad678846, 0xda60b8d0, 0x44042d73,
		0x33031de5, 0xaa0a4c5f, 0xdd0d7cc9, 0x5005713c, 0x270241aa, 0xbe0b1010, 0xc90c2086, 0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f, 0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4, 0x59b33d17,
		0x2eb40d81, 0xb7bd5c3b, 0xc0ba6cad, 0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a, 0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683, 0xe3630b12, 0x94643b84, 0x0d6d6a3e, 0x7a6a5aa8, 0xe40ecf0b,
		0x9309ff9d, 0x0a00ae27, 0x7d079eb1, 0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb, 0x196c3671, 0x6e6b06e7, 0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc, 0xf9b9df6f,
		0x8ebeeff9, 0x17b7be43, 0x60b08ed5, 0xd6d6a3e8, 0xa1d1937e, 0x38d8c2c4, 0x4fdff252, 0xd1bb67f1, 0xa6bc5767, 0x3fb506dd, 0x48b2364b, 0xd80d2bda, 0xaf0a1b4c, 0x36034af6, 0x41047a60, 0xdf60efc3,
		0xa867df55, 0x316e8eef, 0x4669be79, 0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236, 0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f, 0xc5ba3bbe, 0xb2bd0b28, 0x2bb45a92, 0x5cb36a04, 0xc2d7ffa7,
		0xb5d0cf31, 0x2cd99e8b, 0x5bdeae1d, 0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a, 0x9c0906a9, 0xeb0e363f, 0x72076785, 0x05005713, 0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38, 0x92d28e9b,
		0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21, 0x86d3d2d4, 0xf1d4e242, 0x68ddb3f8, 0x1fda836e, 0x81be16cd, 0xf6b9265b, 0x6fb077e1, 0x18b74777, 0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c, 0x8f659eff,
		0xf862ae69, 0x616bffd3, 0x166ccf45, 0xa00ae278, 0xd70dd2ee, 0x4e048354, 0x3903b3c2, 0xa7672661, 0xd06016f7, 0x4969474d, 0x3e6e77db, 0xaed16a4a, 0xd9d65adc, 0x40df0b66, 0x37d83bf0, 0xa9bcae53,
		0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9, 0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6, 0xbad03605, 0xcdd70693, 0x54de5729, 0x23d967bf, 0xb3667a2e, 0xc4614ab8, 0x5d681b02, 0x2a6f2b94, 0xb40bbe37,
		0xc30c8ea1, 0x5a05df1b, 0x2d02ef8d };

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
	if (((status & 0xF0) == MUDI_MIDI_NOTE_ON) && (velocity != 0)) {
		return 1;
	} else {
		return 0;
	}
}

uint8_t mudi_utils_is_note_off(uint8_t status, uint8_t velocity) {
	if (((status & 0xF0) == MUDI_MIDI_NOTE_OFF) || (((status & 0xF0) == MUDI_MIDI_NOTE_ON) && (velocity == 0))) {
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
#else
	(void) us_tm;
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
#if defined(MUDI_USE_KEYBED) && MUDI_USE_KEYBED == TRUE
	uint8_t cond3 = config_ptr->keybed_config.keybed_function == ME_KEYBED_FUNCTION_TRANSPOSE;
#else
	uint8_t cond3 = 0;
#endif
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

int mudi_utils_strtoba(const char* str, void* buf) {
	int count = 0;
	uint8_t* b = (uint8_t*) buf;
	while (*str) {
		int c = *str++;
		if (c == ' ')
			continue;
		if (c >= 'a') {
			c = c - 'a' + 10;
		} else if (c >= 'A') {
			c = c - 'A' + 10;
		} else {
			c = c - '0';
		}
		if ((c > 0x0F) || (c < 0))
			continue;
		if (count++ & 0x01) {
			*b++ |= (uint8_t) c;
		} else {
			*b = (uint8_t) c << 4;
		}
	}
	return count;
}

uint32_t mudi_utils_crc32(uint32_t crc, const void* buf, size_t len) {
	const uint8_t* p;
	crc = crc ^ ~0U;

	p = (const uint8_t*) buf;

	while (len--)
		crc = crc32_table[(crc ^ *p++) & 0xFF] ^ (crc >> 8);

	return crc ^ ~0U;

}

uint8_t mudi_utils_timediv_to_byte(float timediv) {
	uint8_t out = 0;

	if(timediv == MT_SCALE_1_4) {
		out = 0;
	} else if (timediv == MT_SCALE_1_4T) {
		out = 1;
	} else if (timediv == MT_SCALE_1_8) {
		out = 2;
	} else if (timediv == MT_SCALE_1_8T) {
		out = 3;
	} else if (timediv == MT_SCALE_1_16) {
		out = 4;
	} else if (timediv == MT_SCALE_1_16T) {
		out = 5;
	} else if (timediv == MT_SCALE_1_32) {
		out = 6;
	} else if (timediv == MT_SCALE_1_32T) {
		out = 7;
	}

	return out;
}

float mudi_utils_byte_to_timediv(uint8_t byte) {
	float out = 0;

	switch(byte){
	case(0): {
		out = MT_SCALE_1_4;
		break;
	}
	case(1): {
		out = MT_SCALE_1_4T;
		break;
	}
	case(2): {
		out = MT_SCALE_1_8;
		break;
	}
	case(3): {
		out = MT_SCALE_1_8T;
		break;
	}
	case(4): {
		out = MT_SCALE_1_16;
		break;
	}
	case(5): {
		out = MT_SCALE_1_16T;
		break;
	}
	case(6): {
		out = MT_SCALE_1_32;
		break;
	}
	case(7): {
		out = MT_SCALE_1_32T;
		break;
	}
	}

	return out;
}

void mudi_utils_analogToMidiPitchBend16Bit(uint16_t analogValue, uint8_t *lsb, uint8_t *msb) {
    // Riduci il valore da 0-65535 a 0-16383
    uint16_t midiValue = (analogValue * 16383) / 65535;

    // Estrai LSB e MSB
    *lsb = midiValue & 0x7F;        // LSB: i 7 bit meno significativi
    *msb = (midiValue >> 7) & 0x7F; // MSB: i 7 bit successivi
}

void mudi_utils_analogToMidiPitchBend8Bit(uint8_t analogValue, uint8_t *lsb, uint8_t *msb) {
    // Riduci il valore da 0-255 a 0-16383
    uint16_t midiValue = (analogValue * 16383) / 255;

    // Estrai LSB e MSB
    *lsb = midiValue & 0x7F;        // LSB: i 7 bit meno significativi
    *msb = (midiValue >> 7) & 0x7F; // MSB: i 7 bit successivi
}

void mudi_utils_analogToMidiPitchBend15Bit(uint16_t analogValue, uint8_t *lsb, uint8_t *msb) {
    // Riduci il valore da 0-32767 a 0-16383
    uint16_t midiValue = (analogValue * 16383) / 32767;

    // Estrai LSB e MSB
    *lsb = midiValue & 0x7F;        // LSB: i 7 bit meno significativi
    *msb = (midiValue >> 7) & 0x7F; // MSB: i 7 bit successivi
}

void mudi_utils_analogToMidiPitchBend14Bit(uint16_t value14, uint8_t *lsb, uint8_t *msb) {
    // Estrae LSB e MSB dai 14 bit del valore
    *lsb = value14 & 0x7F;        // LSB: i 7 bit meno significativi
    *msb = (value14 >> 7) & 0x7F; // MSB: i 7 bit successivi
}

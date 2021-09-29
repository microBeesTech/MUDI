/*
 * keyboard.c
 *
 *  Created on: 17/lug/2019
 *      Author: Administrator
 */
#include "mudi.h"

void _mudi_keyboard_scan_keyboard_line( uint8_t);
void _mudi_keyboard_broadcast_note_off( uint8_t);
void _mudi_keyboard_broadcast_note_on( uint8_t);
void _mudi_keyboard_reset_state( uint8_t);

mudi_keys_t mudi_keys;
extern mudi_config_t mudi_config;

time_msecs_t last_btn_interaction_time_ms;

void mudi_keyboard_init() {
	/**
	 * KBD/SW_SCAN_IN_X (outputs)
	 * Keyboard matrix Break/mark lines initialization
	 */
	// KB/SW_SCAN_IN
	/*for(uint8_t i=0; i<mudi_config.keyboard_config.num_in_lines; i++) {
		palSetLineMode(mudi_config.keyboard_config.in_lines[i], PAL_MODE_INPUT_PULLUP);
	}*/

	/**
	 * KBD/SW_SCAN_OUT_X (inputs)
	 * Keyboard matrix row enable lines
	 */
	// KB_SCAN_OUT
	/*for(uint8_t i=0; i<mudi_config.keyboard_config.num_out_lines; i++) {
		palSetLine(mudi_config.keyboard_config.out_lines[i]);
	}*/
}
/**
 * Prepare a message for the MailBox with:
 * - NOTE OFF code
 */
void _mudi_keyboard_broadcast_note_off(uint8_t kNum) {
	uint8_t note;

	if (kNum + 5 < 0) {
		note = 0;
	} else if (kNum + 5 > 127) {
		note = 127;
	} else {
		note = kNum + 5;
	}

	//swing_utils_send_messageI(SWING_SOURCE_KEYBOARD, MIDI_NOTE_OFF | swing_settings.midi_user_channel, note, VELOCITY_ON_NOTE_OFF_VALUE);
	/*uint8_t mData[5] = { SWING_MSG_CODE_KEY_NOTE_EVENT, MIDI_NOTE_OFF
	 | swing_settings.midi_user_channel, note,
	 VELOCITY_ON_NOTE_OFF_VALUE, kNum };*/
	//swing_mm_send_message(&mData[0], 5, 1);
}

/**
 * Prepare a message for the Queue with:
 * - NOTE ON code
 * - Encoded Key Num using kNum variable and Octave+/- variable state
 * - a coded value of velocity read from swk->key_velocity[kNum]
 */
void _mudi_keyboard_broadcast_note_on(uint8_t kNum) {
	uint8_t note;

	if (kNum + 5 < 0) {
		note = 0;
	} else if (kNum + 5 > 127) {
		note = 127;
	} else {
		note = kNum + 5;
	}

	//swing_utils_send_messageI(SWING_SOURCE_KEYBOARD, MIDI_NOTE_ON | swing_settings.midi_user_channel, note, veloc);
	//Velocity value is calculated in swing_engine.c --> swing_engine_manage_key_note_event(..) method
	/*uint8_t mData[5] = { SWING_MSG_CODE_KEY_NOTE_EVENT, MIDI_NOTE_ON
	 | swing_settings.midi_user_channel, note, 0, kNum };*/
	//swing_mm_send_message(&mData[0], 5, 1);
}

void _mudi_keyboard_scan_keyboard_line(uint8_t en_ln) {
	//enable lines are active LOW
	palClearLine(mudi_config.keyboard_config.out_lines[en_ln]);

	//Do not comment the line... needed to let the hardware react to line enabling
	time_msecs_t key_now = chTimeI2MS(chVTGetSystemTimeX());

	for (uint8_t u = 0; u < mudi_config.keyboard_config.num_in_lines; u++) {
		uint8_t key_num = 31 - (((en_ln / 2) * 8) + u);

		if ((en_ln % 2) == 0) {
			//If there's a zero on this line is a BRK
			if(mudi_config.keyboard_config.in_lines[u] == PAL_LOW){
				if (mudi_keys.key_state[key_num] == KEY_IDLE_STATE) {
					//Save the BRK arrive time
					mudi_keys.key_velocity[key_num] = chVTGetSystemTimeX();
					mudi_keys.key_state[key_num] = KEY_BRK_STATE;
				}
			} else {
				if (mudi_keys.key_state[key_num] == KEY_MK_STATE) {
					//Reset and send Note OFF
					mudi_keys.key_state[key_num] = KEY_IDLE_STATE;
					_mudi_keyboard_broadcast_note_off(key_num);
				} else {
					mudi_keys.key_state[key_num] = KEY_IDLE_STATE;
				}
			}
		} else {
			//If there's a zero on this line is a MK
			if(mudi_config.keyboard_config.in_lines[u] == PAL_LOW){
				if ((mudi_keys.key_state[key_num] == KEY_BRK_STATE)) {
					//calculating elapsed time since BRK
					systime_t end = chVTGetSystemTimeX();
					systime_t start = mudi_keys.key_velocity[key_num];

					mudi_keys.key_velocity[key_num] = mudi_utils_get_time_delta(start, end);
					mudi_keys.key_state[key_num] = KEY_MK_STATE;
					_mudi_keyboard_broadcast_note_on(key_num);
				}
			}
		}
	}
	key_now++;
	//reset the scan line
	palSetLine(mudi_config.keyboard_config.out_lines[en_ln]);
}

void _mudi_keyboard_reset_state(uint8_t key_num) {
	mudi_keys.key_state[key_num] = KEY_IDLE_STATE;
}

static void gpt_keys_scan_cb(GPTDriver *gptp) {
	(void) gptp;

	chSysLockFromISR();
	//Keyboard scan lines
	for (uint8_t y = 0; y < mudi_config.keyboard_config.num_out_lines; y++) {
		_mudi_keyboard_scan_keyboard_line(y);
	}
	chSysUnlockFromISR();
}

static const GPTConfig gpt_keys_scan_cfg = { 100000, /* timer clock.*/
gpt_keys_scan_cb, /* Timer callback.*/
0, 0 };

void mudi_keyboard_start() {
	for (uint8_t y = 0; y < MUDI_KEYBOARD_KEYS_NUM; y++) {
		mudi_keys.key_state[y] = 0;
		mudi_keys.key_velocity[y] = 0;
	}

	gptStart(mudi_config.keyboard_config.gptDriver, &gpt_keys_scan_cfg);
	gptStartContinuous(mudi_config.keyboard_config.gptDriver, 20); //5kHz
}

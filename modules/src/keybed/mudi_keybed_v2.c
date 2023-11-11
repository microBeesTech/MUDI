/*
 * keyboard.c
 *
 *  Created on: 17/lug/2019
 *      Author: Administrator
 */
#include "mudi.h"

void _mudi_keybed_scan_line( uint8_t);
void _mudi_keybed_broadcast_note_off( uint8_t);
void _mudi_keybed_broadcast_note_on( uint8_t);
void _mudi_keybed_reset_state( uint8_t);
void _mudi_keybed_scan_button_line(uint8_t en_ln);
void _mudi_keybed_check_btnI(uint8_t btnNum, uint8_t btnValue);

extern mudi_config_t *config_ptr;

mudi_keybed_t mudi_keys;

time_msecs_t last_btn_interaction_time_ms;

void mudi_keybed_init() {
	/**
	 * KBD/SW_SCAN_IN_X
	 * Keyboard matrix Break/mark lines initialization
	 */
	// KB/SW_SCAN_IN
	for (uint8_t i = 0; i < config_ptr->keybed_config.num_in_lines; i++) {
		palSetLineMode(config_ptr->keybed_config.in_lines[i], PAL_MODE_INPUT_PULLUP);
	}

	/**
	 * KBD/SW_SCAN_OUT_X
	 * Keyboard matrix row enable lines
	 */
	// KB_SCAN_OUT uses multiplexed enablers with KEYSCAN_COL_DATA and KEYSCAN_COL_CLK
	palSetLine(config_ptr->keybed_config.keyscan_data_line);

	for (uint8_t i = 0; i < config_ptr->keybed_config.num_out_lines; i++) {
		palSetLine(config_ptr->keybed_config.keyscan_clk_line);
		palSetLine(config_ptr->keybed_config.keyscan_data_line); //Just to wait some cycles...
		palClearLine(config_ptr->keybed_config.keyscan_clk_line);
	}

	for (uint8_t i = 0; i < config_ptr->keybed_config.num_button_out_lines; i++) {
		palSetLine(config_ptr->keybed_config.keyscan_clk_line);
		palSetLine(config_ptr->keybed_config.keyscan_data_line); //Just to wait some cycles...
		palClearLine(config_ptr->keybed_config.keyscan_clk_line);
	}
}
/**
 * Prepare a message for the MailBox with:
 * - NOTE OFF code
 */
void _mudi_keybed_broadcast_note_off(uint8_t kNum) {
	mudi_message_t msg;

	msg.sender = MUDI_KEYBED_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_KEYBED_EVENT;
	msg.msg_data[0] = MUDI_MIDI_NOTE_OFF;
	msg.msg_data[1] = kNum;
	msg.msg_len = 2;
	mudi_engine_send_message(&msg, 1);
}

/**
 * Prepare a message for the Queue with:
 * - NOTE ON code
 * - Encoded Key Num using kNum variable and Octave+/- variable state
 * - a coded value of velocity read from swk->key_time[kNum]
 */
void _mudi_keybed_broadcast_note_on(uint8_t kNum) {
	mudi_message_t msg;

	msg.sender = MUDI_KEYBED_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_KEYBED_EVENT;
	msg.msg_data[0] = MUDI_MIDI_NOTE_ON;
	msg.msg_data[1] = kNum;
	msg.msg_len = 2;
	msg.time = mudi_keys.key_time[kNum];
	mudi_engine_send_message(&msg, 1);
}

void _mudi_keybed_scan_line(uint8_t en_ln) {
	//Do not comment the line... needed to let the hardware react to line enabling
	systime_t key_now = chVTGetSystemTimeX();

	for (uint8_t u = 0; u < config_ptr->keybed_config.num_in_lines; u++) {
		uint8_t key_num = (((en_ln / 2) * config_ptr->keybed_config.num_in_lines) + u);

		if ((en_ln % 2) == 0) {
			//If there's a zero on this line is a BRK
			if (palReadLine(config_ptr->keybed_config.in_lines[u]) == PAL_LOW) {
				if (mudi_keys.key_state[key_num] == KEY_IDLE_STATE) {
					//Save the BRK arrive time
					mudi_keys.key_time[key_num] = key_now;
					mudi_keys.key_state[key_num] = KEY_BRK_STATE;
				}
			} else {
				if (mudi_keys.key_state[key_num] == KEY_MK_STATE) {
					//Reset and send Note OFF
					mudi_keys.key_state[key_num] = KEY_IDLE_STATE;
					_mudi_keybed_broadcast_note_off(key_num);
				} else {
					mudi_keys.key_state[key_num] = KEY_IDLE_STATE;
				}
			}
		} else {
			//If there's a zero on this line is a MK
			if (palReadLine(config_ptr->keybed_config.in_lines[u]) == PAL_LOW) {
				if ((mudi_keys.key_state[key_num] == KEY_BRK_STATE)) {
					//calculating elapsed time since BRK
					systime_t end = key_now;
					systime_t start = mudi_keys.key_time[key_num];

					mudi_keys.key_time[key_num] = mudi_utils_get_time_delta(start, end);
					mudi_keys.key_state[key_num] = KEY_MK_STATE;
					_mudi_keybed_broadcast_note_on(key_num);
				}
			}
		}
	}

	key_now++;
}

void _mudi_keybed_scan_button_line(uint8_t en_ln) {
	//Do not comment the line... needed to let the hardware react to line enabling
	time_msecs_t key_now = chTimeI2MS(chVTGetSystemTimeX());

	for (uint8_t u = 0; u < config_ptr->keybed_config.num_in_lines; u++) {
		uint8_t btn_num = (en_ln * config_ptr->keybed_config.num_in_lines) + u;

		uint8_t btnIndex = btn_num / 8;
		uint8_t checkLine = palReadLine(config_ptr->keybed_config.in_lines[u]);

		if (checkLine == PAL_LOW) {
			config_ptr->keybed_config.buttons.buttons_status_var[btnIndex] |= (1U << (btn_num % 8));
		} else {
			config_ptr->keybed_config.buttons.buttons_status_var[btnIndex] &= ~(1U << (btn_num % 8));
		}

		if (config_ptr->keybed_config.buttons.buttons_status_var[btnIndex] != config_ptr->keybed_config.buttons.buttons_history_var[btnIndex]) {
			time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
			config_ptr->keybed_config.buttons.buttons_history_var[btnIndex] = config_ptr->keybed_config.buttons.buttons_status_var[btnIndex];
			_mudi_keybed_check_btnI(btn_num, (config_ptr->keybed_config.buttons.buttons_status_var[btnIndex] >> (btn_num % 8)) & 0x01);
		}
	}

	key_now++;
}

void _mudi_keybed_check_btnI(uint8_t btnNum, uint8_t btnValue) {
	mudi_message_t msg;
	msg.sender = MUDI_KEYBED_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_KEYBED_EVENT;
	msg.msg_data[0] = MUDI_MIDI_CONTROL_CHANGE;
	msg.msg_data[1] = btnNum;
	msg.msg_data[2] = btnValue;
	msg.msg_len = 3;
	mudi_engine_send_message(&msg, 1);
}

void _mudi_keybed_reset_state(uint8_t key_num) {
	mudi_keys.key_state[key_num] = KEY_IDLE_STATE;
}

#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
static void gpt_keys_scan_cb(GPTDriver *gptp) {
	(void) gptp;

	chSysLockFromISR();

	//Keyboard scan lines
	palClearLine(config_ptr->keybed_config.keyscan_data_line);

	for (uint8_t y = 0; y < config_ptr->keybed_config.num_out_lines; y++) {
		//enable lines are active LOW
		palSetLine(config_ptr->keybed_config.keyscan_clk_line);
		palClearLine(config_ptr->keybed_config.keyscan_clk_line);

		if (y == 0) {
			palSetLine(config_ptr->keybed_config.keyscan_data_line);
		}

		_mudi_keybed_scan_line(y);
	}

	for (uint8_t y = 0; y < config_ptr->keybed_config.num_button_out_lines; y++) {
		//enable lines are active LOW
		palSetLine(config_ptr->keybed_config.keyscan_clk_line);
		palClearLine(config_ptr->keybed_config.keyscan_clk_line);

		if (y == 0) {
			palSetLine(config_ptr->keybed_config.keyscan_data_line);
		}

		_mudi_keybed_scan_button_line(y);
	}

	//reset the last scan line
	palSetLine(config_ptr->keybed_config.keyscan_clk_line);
	palClearLine(config_ptr->keybed_config.keyscan_clk_line);

	chSysUnlockFromISR();
}

static const GPTConfig gpt_keys_scan_cfg = { 1000000, /* timer clock.*/
gpt_keys_scan_cb, /* Timer callback.*/
0, 0 };
#endif

void mudi_keybed_start() {
	/*for (uint8_t y = 0; y < MUDI_KEYBOARD_KEYS_NUM; y++) {
		mudi_keys.key_state[y] = 0;
		mudi_keys.key_time[y] = 0;
	}*/

#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
	gptStart(config_ptr->keybed_config.gptDriver, &gpt_keys_scan_cfg);
	gptStartContinuous(config_ptr->keybed_config.gptDriver, 1000); //2kHz
#endif
}

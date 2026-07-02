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

/*
 * Settling delay for input lines after an OUT line transition.
 * Required because IN lines use internal pull-up (~50 kOhm) and the
 * parasitic capacitance of the scan matrix yields RC ~ 2.5 us. Without this
 * delay, palReadLine() right after palClearLine() can sample an in-transit
 * level and leak the keybed press into the subsequent button scan, producing
 * spurious BUTTON events (e.g. pressing key 4 falsely triggers OCTAVE_UP).
 *
 * Uses ChibiOS chSysPolledDelayX (ISR-safe, hardware-backed via DWT cycle
 * counter on Cortex-M). MUDI_KEYBED_SETTLE_CYCLES expresses ~3 us in CPU
 * cycles. The application is expected to define this in mudiconf.h based on
 * the target's SystemCoreClock; we fall back to 1440 cycles (=3us @ 480 MHz,
 * matching STM32H7 family at full speed).
 */
#ifndef MUDI_KEYBED_SETTLE_CYCLES
#define MUDI_KEYBED_SETTLE_CYCLES   1440U
#endif

static inline void mudi_keybed_settle_delay(void) {
	chSysPolledDelayX(MUDI_KEYBED_SETTLE_CYCLES);
}

extern mudi_config_t *config_ptr;

/*
 * Actively discharge all IN lines by forcing them high (push-pull), waiting
 * one settle window, then restoring pull-up input mode. Used between scan
 * phases that share the same IN lines, when a still-held key/button would
 * otherwise leak its low level into the next phase's sampling (e.g.
 * keybed -> button, or OUT_ODD -> OUT_EVEN inside the button scan where
 * OCTAVE- (btn 2 on ODD/IN_3) leaks to CC (btn 10 on EVEN/IN_3)).
 */
static inline void mudi_keybed_discharge_in_lines(void) {
	for (uint8_t i = 0; i < config_ptr->keybed_config.num_in_lines; i++) {
		palSetLineMode(config_ptr->keybed_config.in_lines[i], PAL_MODE_OUTPUT_PUSHPULL);
		palSetLine(config_ptr->keybed_config.in_lines[i]);
	}
	mudi_keybed_settle_delay();
	for (uint8_t i = 0; i < config_ptr->keybed_config.num_in_lines; i++) {
		palSetLineMode(config_ptr->keybed_config.in_lines[i], PAL_MODE_INPUT_PULLUP);
	}
}

mudi_keybed_t mudi_keys;

time_msecs_t last_btn_interaction_time_ms;

void mudi_keybed_init() {
	/**
	 * KBD/SW_SCAN_IN_X (outputs)
	 * Keyboard matrix Break/mark lines initialization
	 */
	// KB/SW_SCAN_IN
	for (uint8_t i = 0; i < config_ptr->keybed_config.num_in_lines; i++) {
		palSetLineMode(config_ptr->keybed_config.in_lines[i], PAL_MODE_INPUT_PULLUP);
	}

	/**
	 * KBD/SW_SCAN_OUT_X (inputs)
	 * Keyboard matrix row enable lines
	 */
	// KB_SCAN_OUT
	for (uint8_t i = 0; i < config_ptr->keybed_config.num_out_lines; i++) {
		palSetLine(config_ptr->keybed_config.out_lines[i]);
	}
	for (uint8_t i = 0; i < config_ptr->keybed_config.num_button_out_lines; i++) {
		palSetLine(config_ptr->keybed_config.button_out_lines[i]);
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
	//enable lines are active LOW
	palClearLine(config_ptr->keybed_config.out_lines[en_ln]);

	//Allow IN lines to settle to their new logic level (~5 us) before sampling
	mudi_keybed_settle_delay();

	for (uint8_t u = 0; u < config_ptr->keybed_config.num_in_lines; u++) {
		uint8_t key_num = (MUDI_KEYBOARD_KEYS_NUM - 1) - (((en_ln / 2) * 8) + u);

		if ((en_ln % 2) == 0) {
			//If there's a zero on this line is a BRK
			if (palReadLine(config_ptr->keybed_config.in_lines[u]) == PAL_LOW) {
				if (mudi_keys.key_state[key_num] == KEY_IDLE_STATE) {
					//Save the BRK arrive time
					mudi_keys.key_time[key_num] = chVTGetSystemTimeX();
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
					systime_t end = chVTGetSystemTimeX();
					systime_t start = mudi_keys.key_time[key_num];

					mudi_keys.key_time[key_num] = mudi_utils_get_time_delta(start, end);
					mudi_keys.key_state[key_num] = KEY_MK_STATE;
					_mudi_keybed_broadcast_note_on(key_num);
				}
			}
		}
	}
	//reset the scan line
	palSetLine(config_ptr->keybed_config.out_lines[en_ln]);
}

void _mudi_keybed_scan_button_line(uint8_t en_ln) {
	//lines are active LOW

	palClearLine(config_ptr->keybed_config.button_out_lines[en_ln]);

	//Allow IN lines to settle to their new logic level (~5 us) before sampling
	mudi_keybed_settle_delay();

	for (uint8_t u = 0; u < config_ptr->keybed_config.num_in_lines; u++) {
		uint8_t btn_num = (en_ln * config_ptr->keybed_config.num_in_lines) + u;
		uint8_t btnIndex = btn_num / 8;

		if (palReadLine(config_ptr->keybed_config.in_lines[u]) == PAL_LOW) {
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

	//reset the scan line
	palSetLine(config_ptr->keybed_config.button_out_lines[en_ln]);
}

void _mudi_keybed_check_btnI(uint8_t btnNum, uint8_t btnValue) {
	mudi_message_t msg;
	msg.sender = MUDI_KEYBED_MODULE_ID;
	msg.messageCode = MUDI_MSG_CODE_BUTTON_EVENT;
	msg.msg_data[0] = btnNum;
	msg.msg_data[1] = btnValue;
	msg.msg_len = 2;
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
	for (uint8_t y = 0; y < config_ptr->keybed_config.num_out_lines; y++) {
		_mudi_keybed_scan_line(y);
	}

	// M2: discharge IN lines between keybed and button scans
	mudi_keybed_discharge_in_lines();

	for (uint8_t y = 0; y < config_ptr->keybed_config.num_button_out_lines; y++) {
		_mudi_keybed_scan_button_line(y);
		/* M3: discharge IN lines between button OUT iterations.
		 * Buttons whose btn_num differ by num_in_lines (=8) share the same IN
		 * line but live on opposite OUT lines (PB4 ODD vs PB5 EVEN). A held
		 * button on the previous OUT line keeps that IN line low → next OUT
		 * line reads false press at the same IN idx (e.g. OCTAVE-/CC at IN_3,
		 * FULL_LEVEL/PADBANK_AB at IN_2). */
		if (y + 1 < config_ptr->keybed_config.num_button_out_lines) {
			mudi_keybed_discharge_in_lines();
		}
	}

	chSysUnlockFromISR();
}

static const GPTConfig gpt_keys_scan_cfg = { 100000, /* timer clock.*/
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
	gptStartContinuous(config_ptr->keybed_config.gptDriver, 20); //5kHz
#endif
}

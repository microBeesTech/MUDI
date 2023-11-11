/*
 * mudi_interrupt_buttons.c
 *
 *  Created on: 6 lug 2023
 *      Author: carme
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

static void interruptButtonCallBack(void *arg) {
	uint8_t button_index = (uint8_t)arg;

	chSysLockFromISR();

	uint8_t proceed = 0;
	uint8_t line_status = palReadLine(config_ptr->int_buttons_config.button_lines[button_index]);

	if(line_status != config_ptr->int_buttons_config.button_status[button_index]) {

		mudi_message_t msg;
		msg.sender = MUDI_INT_BUTTONS_MODULE_ID;
		msg.messageCode = MUDI_MSG_CODE_BUTTON_EVENT;
		msg.msg_data[0] = config_ptr->int_buttons_config.button_ids[button_index];

		if (line_status == config_ptr->int_buttons_config.button_active_value[button_index]) {
			systime_t elapsed = chVTGetSystemTimeX() - config_ptr->int_buttons_config.button_debounce_time[button_index];

			if (chTimeI2MS(elapsed) > MUDI_BUTTON_DEBOUNCE_TIME_MS) {
				config_ptr->int_buttons_config.button_status[button_index] = line_status;
				config_ptr->int_buttons_config.button_debounce_time[button_index] = chVTGetSystemTimeX();
				msg.msg_data[1] = 1;
				proceed = 1;
			}
		} else {
			config_ptr->int_buttons_config.button_status[button_index] = line_status;
			msg.msg_data[1] = 0;
			proceed = 1;
		}

		if (proceed) {
			msg.msg_len = 2;
			mudi_engine_send_message(&msg, 1);
		}
	}

	chSysUnlockFromISR();
}

void mudi_interrupt_buttons_init() {
	for (uint8_t y = 0; y < NUM_INT_BUTTONS_USED; y++) {
		palEnableLineEvent(config_ptr->int_buttons_config.button_lines[y], PAL_EVENT_MODE_BOTH_EDGES);
		palSetLineCallback(config_ptr->int_buttons_config.button_lines[y], interruptButtonCallBack, y);

		config_ptr->int_buttons_config.button_debounce_time[y] = 0;
		config_ptr->int_buttons_config.button_status[y] = palReadLine(config_ptr->int_buttons_config.button_lines[y]);
	}
}

void mudi_interrupt_buttons_start() {

}

/*
 * mudi_footswitch.c
 *
 *  Created on: 4 lug 2023
 *      Author: carme
 */
#include "mudi.h"

extern mudi_config_t *config_ptr;

static THD_WORKING_AREA(footswitch_thread_wa, 128);
static THD_FUNCTION(footswitch_thread, arg) {
	(void) arg;
	chRegSetThreadName("footswitch_thread");

	uint8_t footswitch_status_memory = 0;
	uint8_t footswitch_status = 0;
	mudi_message_t msg;

	while (1) {
		if(palReadLine(config_ptr->footswitch_config.footswitch_line) == config_ptr->footswitch_config.footswitch_open_value) {
			footswitch_status = 0;
		} else {
			footswitch_status = 1;
		}

		config_ptr->mudi_play_status.sustain_active = footswitch_status;

		if(footswitch_status != footswitch_status_memory) {
			footswitch_status_memory = footswitch_status;

			//Send message...
			msg.sender = MUDI_FOOTSWITCH_MODULE_ID;
			msg.messageCode = MUDI_MSG_CODE_FOOTSWITCH_EVENT;
			msg.msg_data[0] = footswitch_status_memory;
			msg.msg_len = 1;
			mudi_engine_send_message(&msg, 0);
		}

		chThdSleepMilliseconds(100);
	}
}


void mudi_footswitch_init() {
	switch(config_ptr->footswitch_config.footswitch_polarity) {
	case(MUDI_FOOTSWITCH_OFF_VALUE_AUTOSENSE): {
		config_ptr->footswitch_config.footswitch_open_value = palReadLine(config_ptr->footswitch_config.footswitch_line);
		break;
	}
	case(MUDI_FOOTSWITCH_OFF_VALUE_HIGH): {
		config_ptr->footswitch_config.footswitch_open_value = PAL_HIGH;
		break;
	}
	case(MUDI_FOOTSWITCH_OFF_VALUE_LOW): {
		config_ptr->footswitch_config.footswitch_open_value = PAL_LOW;
		break;
	}
	}
}

void mudi_footswitch_start() {
	chThdCreateStatic(footswitch_thread_wa, sizeof(footswitch_thread_wa), NORMALPRIO + 1, footswitch_thread, NULL);
}

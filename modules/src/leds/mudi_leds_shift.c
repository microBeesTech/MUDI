/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;
leds_play_t lp;

static virtual_timer_t led_vt;
static virtual_timer_t leds_dimmer_vt;

void _ShiftBytes(void);
void _Latch(void);
uint8_t leds_dimmer_period = 0;
uint8_t leds_dimmer_counter = 0;

void leds_dimmer_cb(void);
void led_cb(void);

void led_cb(void) {
	uint8_t y;

	time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
	time_msecs_t delta;

	for (y = 0; y < config_ptr->leds_config.leds_num; y++) {
		if (lp.leds_mode[y] != LED_STATUS_ON && lp.leds_mode[y] != LED_STATUS_OFF) {
			delta = 1000 / lp.leds_mode[y];
			if (now - lp.leds_timing[y] > delta) {
				mudi_leds_toggle_led(y);
				lp.leds_timing[y] = now;
			}
		}
	}

	chSysLockFromISR();

	_ShiftBytes();
	_Latch();
	chVTSetI(&led_vt, chTimeMS2I(10), (vtfunc_t)led_cb, NULL);
	chSysUnlockFromISR();

}

void leds_dimmer_cb() {
	chSysLockFromISR();
	if (leds_dimmer_period) {
		if (leds_dimmer_counter % leds_dimmer_period) {
			palSetLine(config_ptr->leds_config.leds_line_OE);
		}
		else {
			palClearLine(config_ptr->leds_config.leds_line_OE);
		}
		leds_dimmer_counter++;
	}
	else {
		//MAX luminosity
		palClearLine(config_ptr->leds_config.leds_line_OE);
	}
	chVTSetI(&leds_dimmer_vt, chTimeUS2I(200), (vtfunc_t)leds_dimmer_cb, NULL);
	chSysUnlockFromISR();
}

void mudi_leds_init() {
	//config_ptr->leds_config.led_time = chTimeMS2I(10);

	if (config_ptr->leds_config.leds_num > MAX_LEDS_NUM) {
		config_ptr->leds_config.leds_num = MAX_LEDS_NUM;
	}

	config_ptr->leds_config.leds_brightness = 127;

	chVTObjectInit(&led_vt);
}

void mudi_leds_start() {
	mudi_leds_all_off();

	//Enable output
	palClearLine(config_ptr->leds_config.leds_line_OE);
	_ShiftBytes();
	_Latch();

	chVTSet(&led_vt, chTimeMS2I(10), (vtfunc_t)led_cb, NULL);

	//Dimmer timer
	chVTSet(&leds_dimmer_vt, chTimeMS2I(1), (vtfunc_t)leds_dimmer_cb, NULL);
}

void mudi_leds_restore_led(uint8_t led_num) {
	lp.leds_mode[led_num] = lp.leds_history_mode[led_num];

	if (lp.leds_mode[led_num] == LED_STATUS_ON || lp.leds_mode[led_num] == LED_STATUS_OFF) {
		mudi_leds_drive_led(led_num, lp.leds_mode[led_num]);
	}
}

void mudi_leds_toggle_led(uint8_t led_num) {
	if (lp.leds_mode[led_num] == LED_STATUS_ON) {
		mudi_leds_drive_led(led_num, LED_STATUS_OFF);
	}
	else {
		mudi_leds_drive_led(led_num, LED_STATUS_ON);
	}
}

void mudi_leds_all_off() {
	for (uint8_t y = 0; y < config_ptr->leds_config.leds_num; y++) {
		mudi_leds_drive_led(y, LED_STATUS_OFF);
	}
}

void mudi_leds_all_on() {
	for (uint8_t y = 0; y < config_ptr->leds_config.leds_num; y++) {
		mudi_leds_drive_led(y, LED_STATUS_ON);
	}
}

void mudi_leds_drive_led(uint8_t led_num, uint8_t led_val) {
	uint8_t position = led_num / 8;

	if (config_ptr->leds_config.leds_polarity == LEDS_POLARITY_HIGH) {
		if (!led_val) {
			lp.leds_status[position] = (~(1 << (led_num % 8))) & lp.leds_status[position];
		}
		else {
			lp.leds_status[position] = (1 << (led_num % 8)) | lp.leds_status[position];
		}
	}
	else {
		if (led_val) {
			lp.leds_status[position] = (~(1 << (led_num % 8))) & lp.leds_status[position];
		}
		else {
			lp.leds_status[position] = (1 << (led_num % 8)) | lp.leds_status[position];
		}
	}

	lp.leds_history_mode[led_num] = lp.leds_mode[led_num];
	lp.leds_mode[led_num] = led_val;
	lp.leds_timing[led_num] = chTimeI2MS(chVTGetSystemTimeX());
}

void _ShiftBytes() {
	//MAX_LEDS_NUM / 8 bytes...

	uint8_t i;

	/* precondition: latch pin, data pin and clock pin are all low */
	palClearLine(config_ptr->leds_config.leds_line_CS);
	palClearLine(config_ptr->leds_config.leds_line_SDO);
	palClearLine(config_ptr->leds_config.leds_line_SCLK);

	for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
		uint8_t val = lp.leds_status[(MAX_LEDS_NUM / 8) - y - 1];

		for (i = 0; i < 8; i++) { /* shift all the 8 bits */
			/* put data bit */
			if ((val << i) & 0x80) { /* LSB bit first */
				palClearLine(config_ptr->leds_config.leds_line_SDO);
			}
			else {
				palSetLine(config_ptr->leds_config.leds_line_SDO);
			}
			palSetLine(config_ptr->leds_config.leds_line_SCLK); /* CLK high: data gets transfered into memory */
			palSetLine(config_ptr->leds_config.leds_line_SDO); /* data line low */
			palClearLine(config_ptr->leds_config.leds_line_SCLK); /* CLK high: data gets transfered into memory */
		}
	}

}

void _Latch(void) {
	/* send a latch pulse to show the data on the output pins */
	palSetLine(config_ptr->leds_config.leds_line_CS); /* set latch to high */
	palClearLine(config_ptr->leds_config.leds_line_CS); /* set latch to low */
}

void mudi_leds_set_brightness(uint8_t lum) {
	if (lum > 127)
		lum = 127;

	config_ptr->leds_config.leds_brightness = lum;

	lum = lum / 10;
	leds_dimmer_period = 12 - lum;
}

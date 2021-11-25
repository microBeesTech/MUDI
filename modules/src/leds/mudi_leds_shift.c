/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t mudi_config;
leds_play_t lp;

static virtual_timer_t led_vt;
static virtual_timer_t leds_dimmer_vt;

void _ShiftByte(uint32_t);
void _Latch(void);
uint8_t leds_dimmer_period = 0;
uint8_t leds_dimmer_counter = 0;

void leds_dimmer_cb(void);
void led_cb(GPTDriver *gptp);

void led_cb(GPTDriver *gptp) {
	uint8_t y;
	(void) gptp;

	time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
	time_msecs_t delta;

	for (y = 0; y < mudi_config.leds_config.leds_num; y++) {
		if (lp.leds_mode[y] != LED_STATUS_ON && lp.leds_mode[y] != LED_STATUS_OFF) {
			delta = 1000 / lp.leds_mode[y];
			if (now - lp.leds_timing[y] > delta) {
				lp.leds_status ^= 1U << y;
				lp.leds_timing[y] = now;
			}
		}
	}

	chSysLockFromISR();

	_ShiftByte(lp.leds_status);
	_Latch();
	chVTSetI(&led_vt, mudi_config.leds_config.led_time, (vtfunc_t)led_cb, NULL);
	chSysUnlockFromISR();

}

void leds_dimmer_cb() {
	chSysLockFromISR();
	if(leds_dimmer_period) {
		if(leds_dimmer_counter % leds_dimmer_period){
			palSetLine(mudi_config.leds_config.leds_line_OE);
		} else {
			palClearLine(mudi_config.leds_config.leds_line_OE);
		}
		leds_dimmer_counter++;
	} else {
		//MAX luminosity
		palClearLine(mudi_config.leds_config.leds_line_OE);
	}
	chVTSetI(&leds_dimmer_vt, chTimeUS2I(200), (vtfunc_t)leds_dimmer_cb, NULL);
	chSysUnlockFromISR();
}

void mudi_leds_init(ioline_t line_CS, ioline_t line_SDO, ioline_t line_SCLK, ioline_t line_OE, uint8_t leds_polarity) {
	mudi_config.leds_config.leds_line_CS = line_CS;
	mudi_config.leds_config.leds_line_SDO = line_SDO;
	mudi_config.leds_config.leds_line_SCLK = line_SCLK;
	mudi_config.leds_config.leds_line_OE = line_OE;

	mudi_config.leds_config.led_time = chTimeMS2I(25);
	mudi_config.leds_config.leds_polarity = leds_polarity;

	mudi_config.leds_config.leds_num = MAX_LEDS_NUM;

	mudi_config.leds_config.leds_brightness = 127;

	chVTObjectInit(&led_vt);
}

void mudi_leds_start() {
	mudi_leds_all_off();

	//Enable output
	palClearLine(mudi_config.leds_config.leds_line_OE);
	_ShiftByte(lp.leds_status);

	chVTSet(&led_vt, mudi_config.leds_config.led_time, (vtfunc_t)led_cb, NULL);

	//Dimmer timer
	chVTSet(&leds_dimmer_vt, chTimeMS2I(1), (vtfunc_t)leds_dimmer_cb, NULL);
}

void mudi_leds_restore_led(uint8_t led_num) {
	lp.leds_mode[led_num] = lp.leds_history_mode[led_num];

	if (lp.leds_mode[led_num] == LED_STATUS_ON
			|| lp.leds_mode[led_num] == LED_STATUS_OFF) {
		mudi_leds_drive_led(led_num, lp.leds_mode[led_num]);
	}
}

void mudi_leds_toggle_led(uint8_t led_num) {
	if (lp.leds_mode[led_num] == LED_STATUS_ON) {
		mudi_leds_drive_led(led_num, LED_STATUS_OFF);
	} else {
		mudi_leds_drive_led(led_num, LED_STATUS_ON);
	}
}

void mudi_leds_all_off() {
	for (uint8_t y = 0; y < MAX_LEDS_NUM; y++) {
		mudi_leds_drive_led(y, LED_STATUS_OFF);
	}
}

void mudi_leds_all_on() {
	for (uint8_t y = 0; y < MAX_LEDS_NUM; y++) {
		mudi_leds_drive_led(y, LED_STATUS_ON);
	}
}

void mudi_leds_drive_led(uint8_t led_num, uint8_t led_val) {
	if(mudi_config.leds_config.leds_polarity == LEDS_POLARITY_HIGH) {
		if (!led_val) {
			lp.leds_status = (~(0x00000001 << led_num)) & lp.leds_status;
		} else {
			lp.leds_status = (0x00000001 << led_num) | lp.leds_status;
		}
	} else {
		if (led_val) {
			lp.leds_status = (~(0x00000001 << led_num)) & lp.leds_status;
		} else {
			lp.leds_status = (0x00000001 << led_num) | lp.leds_status;
		}
	}
	lp.leds_history_mode[led_num] = lp.leds_mode[led_num];
	lp.leds_mode[led_num] = led_val;
	lp.leds_timing[led_num] = chTimeI2MS(chVTGetSystemTimeX());
}

void _ShiftByte(uint32_t val) {
	uint8_t i;

	/* precondition: latch pin, data pin and clock pin are all low */
	palClearLine(mudi_config.leds_config.leds_line_CS);
	palClearLine(mudi_config.leds_config.leds_line_SDO);
	palClearLine(mudi_config.leds_config.leds_line_SCLK);

	for (i = 0; i < MAX_LEDS_NUM; i++) { /* shift all the 8 bits */
		/* put data bit */
		if ((val << i) & 0x80000000) { /* LSB bit first */
			palClearLine(mudi_config.leds_config.leds_line_SDO);
		} else {
			palSetLine(mudi_config.leds_config.leds_line_SDO);
		}
		palSetLine(mudi_config.leds_config.leds_line_SCLK); /* CLK high: data gets transfered into memory */
		palSetLine(mudi_config.leds_config.leds_line_SDO); /* data line low */
		palClearLine(mudi_config.leds_config.leds_line_SCLK); /* CLK high: data gets transfered into memory */
	}
}

void _Latch(void) {
	/* send a latch pulse to show the data on the output pins */
	palSetLine(mudi_config.leds_config.leds_line_CS); /* set latch to high */
	palClearLine(mudi_config.leds_config.leds_line_CS); /* set latch to low */
}

void mudi_leds_set_brightness(uint8_t lum){
	if(lum > 127) lum = 127;

	mudi_config.leds_config.leds_brightness = lum;

	lum = lum / 10;
	leds_dimmer_period = 12 - lum;
}

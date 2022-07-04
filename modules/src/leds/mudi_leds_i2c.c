/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

/*
 * Synchronization semaphore.
 */
binary_semaphore_t leds_bsem;

leds_play_t lp;

static virtual_timer_t led_vt;

static THD_WORKING_AREA(leds_i2c_thread_wa, 512);
static THD_FUNCTION(leds_i2c_thread, arg) {
	(void) arg;
	chRegSetThreadName("leds_i2c_thread");

	uint8_t rxbyte = 0;
	uint8_t txbyte[2];

	while (1) {
		/* Waiting for an interrupt.*/
		msg_t msg = chBSemWaitTimeout(&leds_bsem, TIME_INFINITE);

		i2cAcquireBus(config_ptr->leds_config.leds_i2cDriver);

		for (uint8_t y = 0; y < 16; y++) {
			txbyte[0] = y;

			if (y < 8) {
				if (y < 4) {
					txbyte[1] = lp.leds_status_low >> (y * 8);
				} else {
					txbyte[1] = lp.leds_status_high >> ((y - 4) * 8);
				}
			} else {
				if (y < 12) {
					txbyte[1] = lp.leds_status_low_2 >> ((y - 8) * 8);
				} else {
					txbyte[1] = lp.leds_status_high_2 >> ((y - 12) * 8);
				}
			}
			i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr, txbyte, 2, &rxbyte, 0, TIME_MS2I(500));
		}
		i2cReleaseBus(config_ptr->leds_config.leds_i2cDriver);
	}
}

void _mudi_leds_i2c_write(void);

void mudi_leds_i2c_cb(GPTDriver *gptp);

void mudi_leds_i2c_cb(GPTDriver *gptp) {
	uint8_t y;
	(void) gptp;

	time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
	time_msecs_t delta;

	for (y = 0; y < config_ptr->leds_config.leds_num; y++) {
		if (lp.leds_mode[y] != LED_STATUS_ON && lp.leds_mode[y] != LED_STATUS_OFF) {
			delta = 1000 / lp.leds_mode[y];
			if (now - lp.leds_timing[y] > delta) {
				if (y < 32) {
					lp.leds_status_low ^= 1U << y;
				} else {
					lp.leds_status_high ^= 1U << (y - 32);
				}
				lp.leds_timing[y] = now;
			}
		}
	}

	chSysLockFromISR();

	//mudi_leds_i2c_ShiftByte(lp.leds_status);
	//mudi_leds_i2c_Latch();

	chVTSetI(&led_vt, config_ptr->leds_config.led_time, (vtfunc_t) mudi_leds_i2c_cb, NULL);
	chSysUnlockFromISR();

}

void mudi_leds_i2c_init() {
	chVTObjectInit(&led_vt);
	lp.leds_status_low = 0;
	lp.leds_status_high = 0;
	lp.leds_status_low_2 = 0;
	lp.leds_status_high_2 = 0;
}

void mudi_leds_i2c_start() {
	chBSemObjectInit(&leds_bsem, true);

	msg_t status = MSG_OK;
	uint8_t rxbyte = 0;
	uint8_t txbyte[3];

	txbyte[0] = 0x81;

	txbyte[0] = 0x21; //Turn ON System Oscillator
	status = i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr, txbyte, 1, &rxbyte, 0, TIME_MS2I(500));

	txbyte[0] = 0x81; //Display ON and Blink OFF
	status = i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr, txbyte, 1, &rxbyte, 0, TIME_MS2I(500));

	txbyte[0] = 0xEF; //Dimming to Max (F)
	status = i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr, txbyte, 1, &rxbyte, 0, TIME_MS2I(500));

	if (status == MSG_OK) {
		mudi_leds_i2c_all_off();
		//chVTSet(&led_vt, config_ptr->leds_config.led_time, (vtfunc_t) mudi_leds_i2c_cb, NULL);

		//Starts the i2c thread (with aquire/release bus)
		chThdCreateStatic(leds_i2c_thread_wa, sizeof(leds_i2c_thread_wa), NORMALPRIO + 1, leds_i2c_thread, NULL);
	}
}

void mudi_leds_i2c_restore_led(uint8_t led_num) {
	lp.leds_mode[led_num] = lp.leds_history_mode[led_num];

	if (lp.leds_mode[led_num] == LED_STATUS_ON || lp.leds_mode[led_num] == LED_STATUS_OFF) {
		mudi_leds_i2c_drive_led(led_num, lp.leds_mode[led_num]);
	}
}

void mudi_leds_i2c_toggle_led(uint8_t led_num) {
	if (lp.leds_mode[led_num] == LED_STATUS_ON) {
		mudi_leds_i2c_drive_led(led_num, LED_STATUS_OFF);
	} else {
		mudi_leds_i2c_drive_led(led_num, LED_STATUS_ON);
	}
}

void mudi_leds_i2c_all_off() {
	lp.leds_status_low = 0;
	lp.leds_status_high = 0;
	lp.leds_status_low_2 = 0;
	lp.leds_status_high_2 = 0;
	_mudi_leds_i2c_write();
}

void mudi_leds_i2c_all_on() {
	lp.leds_status_low = 0xFFFFFFFF;
	lp.leds_status_high = 0xFFFFFFFF;
	lp.leds_status_low_2 = 0xFFFFFFFF;
	lp.leds_status_high_2 = 0xFFFFFFFF;
	_mudi_leds_i2c_write();
}

void mudi_leds_i2c_drive_led(uint8_t led_num, uint8_t led_val) {
	if (led_num <= MAX_LEDS_NUM) {
		if (led_num < 64) {
			//0-63
			if (!led_val) {
				if (led_num < 32) {
					lp.leds_status_low = (~(1 << led_num)) & lp.leds_status_low;
				} else {
					lp.leds_status_high = (~(1 << (led_num - 32))) & lp.leds_status_high;
				}
			} else {
				if (led_num < 32) {
					lp.leds_status_low = (1 << led_num) | lp.leds_status_low;
				} else {
					lp.leds_status_high = (1 << (led_num - 32)) | lp.leds_status_high;
				}
			}
		} else {
			//64-128
			if (!led_val) {
				if (led_num < (32 + 64)) {
					lp.leds_status_low_2 = (~(1 << (led_num - 64))) & lp.leds_status_low_2;
				} else {
					lp.leds_status_high_2 = (~(1 << (led_num - (32 + 64)))) & lp.leds_status_high_2;
				}
			} else {
				if (led_num < (32 + 64)) {
					lp.leds_status_low_2 = (1 << (led_num - 64)) | lp.leds_status_low_2;
				} else {
					lp.leds_status_high_2 = (1 << (led_num - (32 + 64))) | lp.leds_status_high_2;
				}
			}
		}

		lp.leds_history_mode[led_num] = lp.leds_mode[led_num];
		lp.leds_mode[led_num] = led_val;
		lp.leds_timing[led_num] = chTimeI2MS(chVTGetSystemTimeX());

		_mudi_leds_i2c_write();
	}
}

void mudi_leds_i2c_set_brightness(uint8_t lum) {
	if (lum > 127)
		lum = 127;

	config_ptr->leds_config.leds_brightness = lum;
}

void _mudi_leds_i2c_write() {
	chBSemSignal(&leds_bsem);
}

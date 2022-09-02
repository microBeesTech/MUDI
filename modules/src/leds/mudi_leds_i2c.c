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

leds_play_t lp[MUDI_LEDS_I2C_DEVICES_NUM];
uint8_t deviceToUpdate = 0;
uint8_t transactionMode = 1;

static THD_WORKING_AREA(leds_i2c_thread_wa, 512);
static THD_FUNCTION( leds_i2c_thread, arg) {
	(void)arg;
	chRegSetThreadName("leds_i2c_thread");

	uint8_t rxbyte = 0;
	uint8_t txbyte[24];

	while (1) {
		/* Waiting for an interrupt.*/
		msg_t msg = chBSemWaitTimeout(&leds_bsem, TIME_INFINITE);

		i2cAcquireBus(config_ptr->leds_config.leds_i2cDriver);

		if (deviceToUpdate == 255) {
			//ALL Devices

			for (uint8_t k = 0; k < config_ptr->leds_config.leds_i2c_devices_num; k++) {
				for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
					txbyte[0] = y;
					if ((lp[k].leds_mode[y] == LED_MODE_ON) || (lp[k].leds_mode[y] == LED_MODE_OFF)) {
						txbyte[1] = lp[k].leds_status[y];
						i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, lp[k].leds_device_address, txbyte, 2, &rxbyte, 0, TIME_MS2I(500));
					}
				}
			}
		}
		else {
			uint8_t transactionSize = (MAX_LEDS_NUM / 8) + 1;
			txbyte[0] = 0;

			for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
				txbyte[1 + y] = lp[deviceToUpdate].leds_status[y];
			}

			i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, lp[deviceToUpdate].leds_device_address, txbyte, transactionSize, &rxbyte, 0, TIME_MS2I(500));

			/*for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
				txbyte[0] = y;
				if ((lp[deviceToUpdate].leds_mode[y] == LED_MODE_ON) || (lp[deviceToUpdate].leds_mode[y] == LED_MODE_OFF)) {
					txbyte[1] = lp[deviceToUpdate].leds_status[y];
					i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, lp[deviceToUpdate].leds_device_address, txbyte, 2, &rxbyte, 0, TIME_MS2I(500));
				}
			}*/
		}

		i2cReleaseBus(config_ptr->leds_config.leds_i2cDriver);
	}
}

static THD_WORKING_AREA(leds_i2c_blink_thread_wa, 512);
static THD_FUNCTION( leds_i2c_blink_thread, arg) {
	(void)arg;
	chRegSetThreadName("leds_i2c_blink_thread");

	while (1) {
		time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
		time_msecs_t delta;

		for (uint8_t k = 0; k < config_ptr->leds_config.leds_i2c_devices_num; k++) {
			for (uint8_t y = 0; y < MAX_LEDS_NUM; y++) {
				if (lp[k].leds_mode[y] >= 2) {
					delta = 1000 / lp[k].leds_mode[y];
					if (now - lp[k].leds_timing[y] > delta) {
						mudi_leds_i2c_toggle_led(k, y);
						lp[k].leds_timing[y] = now;
					}
				}
			}
		}
		chThdSleepMilliseconds(50);
	}
}

void _mudi_leds_i2c_write( uint8_t);

void mudi_leds_i2c_init() {
	for (uint8_t y = 0; y < config_ptr->leds_config.leds_i2c_devices_num; y++) {
		for (uint8_t i = 0; i < MAX_LEDS_NUM; i++) {
			lp[y].leds_status[i] = 0;
			//lp[y].leds_mode[i] = LED_STATUS_NO_BLINK;
		}
	}
	transactionMode = 0;
}

void mudi_leds_i2c_start() {
	chBSemObjectInit(&leds_bsem, true);

	msg_t status = MSG_OK;
	uint8_t rxbyte = 0;
	uint8_t txbyte[3];

	for (uint8_t y = 0; y < config_ptr->leds_config.leds_i2c_devices_num; y++) {
		txbyte[0] = 0x81;

		txbyte[0] = 0x21; //Turn ON System Oscillator
		status = i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr[y], txbyte, 1, &rxbyte, 0, TIME_MS2I(500));

		txbyte[0] = 0x81; //Display ON and Blink OFF
		status = i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr[y], txbyte, 1, &rxbyte, 0, TIME_MS2I(500));

		txbyte[0] = 0xEF; //Dimming to Max (F)
		status = i2cMasterTransmitTimeout(config_ptr->leds_config.leds_i2cDriver, config_ptr->leds_config.leds_i2c_addr[y], txbyte, 1, &rxbyte, 0, TIME_MS2I(500));
	}

	//Starts the i2c thread (with aquire/release bus)
	chThdCreateStatic(leds_i2c_thread_wa, sizeof(leds_i2c_thread_wa), NORMALPRIO + 1, leds_i2c_thread, NULL);

	chThdCreateStatic(leds_i2c_blink_thread_wa, sizeof(leds_i2c_blink_thread_wa), NORMALPRIO + 1, leds_i2c_blink_thread, NULL);
}

void mudi_leds_i2c_restore_led(uint8_t deviceNum, uint8_t led_num) {
	lp[deviceNum].leds_mode[led_num] = lp[deviceNum].leds_history_mode[led_num];
}

void mudi_leds_i2c_toggle_led(uint8_t deviceNum, uint8_t led_num) {
	uint8_t position = led_num / 8;

	uint8_t old_val = (lp[deviceNum].leds_status[position] >> (led_num % 8)) & 0x01;

	if (old_val == LED_MODE_ON) {
		mudi_leds_i2c_drive_led(deviceNum, led_num, LED_MODE_OFF, lp[deviceNum].leds_mode[led_num]);
	}
	else {
		mudi_leds_i2c_drive_led(deviceNum, led_num, LED_MODE_ON, lp[deviceNum].leds_mode[led_num]);
	}
}

void mudi_leds_i2c_all_off(uint8_t deviceNum) {

	for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
		lp[deviceNum].leds_status[y] = 0;
		lp[deviceNum].leds_device_address = config_ptr->leds_config.leds_i2c_addr[deviceNum];
	}
	_mudi_leds_i2c_write(255);
}

void mudi_leds_i2c_all_on(uint8_t deviceNum) {

	for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
		lp[deviceNum].leds_status[y] = 0xFF;
		lp[deviceNum].leds_device_address = config_ptr->leds_config.leds_i2c_addr[deviceNum];
	}
	_mudi_leds_i2c_write(255);
}

void mudi_leds_i2c_startTransaction() {
	transactionMode = 1;
}

void mudi_leds_i2c_endTransaction(uint8_t deviceNum) {
	transactionMode = 0;
	_mudi_leds_i2c_write(deviceNum);
}

void mudi_leds_i2c_drive_led(uint8_t deviceNum, uint8_t led_num, uint8_t led_val, uint8_t mode) {

	if (led_num < MAX_LEDS_NUM) {
		lp[deviceNum].leds_device_address = config_ptr->leds_config.leds_i2c_addr[deviceNum];

		uint8_t position = led_num / 8;

		if (!led_val) {
			lp[deviceNum].leds_status[position] = (~(1 << (led_num % 8))) & lp[deviceNum].leds_status[position];
		}
		else {
			lp[deviceNum].leds_status[position] = (1 << (led_num % 8)) | lp[deviceNum].leds_status[position];
		}

		lp[deviceNum].leds_history_mode[led_num] = lp[deviceNum].leds_mode[led_num];
		lp[deviceNum].leds_mode[led_num] = mode;
		lp[deviceNum].leds_timing[led_num] = chTimeI2MS(chVTGetSystemTimeX());

		if(!transactionMode) {
			_mudi_leds_i2c_write(deviceNum);
		}
	}
}

void mudi_leds_i2c_set_brightness(uint8_t lum) {
	if (lum > 127)
		lum = 127;

	config_ptr->leds_config.leds_brightness = lum;
}

void _mudi_leds_i2c_write(uint8_t deviceNum) {
	deviceToUpdate = deviceNum;
	chBSemSignal(&leds_bsem);
}

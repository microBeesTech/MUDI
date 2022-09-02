/*
 * leds.h
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#ifndef MODULES_LEDS_LEDS_H_
#define MODULES_LEDS_LEDS_H_

#include "mudi_leds.h"

void mudi_leds_i2c_init(void);
void mudi_leds_i2c_start(void);
void mudi_leds_i2c_drive_led(uint8_t, uint8_t, uint8_t, uint8_t);
void mudi_leds_i2c_restore_led(uint8_t, uint8_t);
void mudi_leds_i2c_toggle_led(uint8_t, uint8_t);
void mudi_leds_i2c_all_off(uint8_t);
void mudi_leds_i2c_all_on(uint8_t);
void mudi_leds_i2c_set_brightness(uint8_t brightness);
void mudi_leds_i2c_startTransaction(void);
void mudi_leds_i2c_endTransaction(uint8_t deviceNum);

#endif /* MODULES_LEDS_LEDS_H_ */

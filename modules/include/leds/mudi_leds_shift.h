/*
 * leds.h
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#ifndef MODULES_LEDS_LEDS_H_
#define MODULES_LEDS_LEDS_H_

#include "mudi_leds.h"

void mudi_leds_init(ioline_t line_CS, ioline_t line_SDO, ioline_t line_SCLK, ioline_t line_OE, uint8_t leds_polarity);
void mudi_leds_start(void);
void mudi_leds_drive_led(uint8_t, uint8_t);
void mudi_leds_restore_led(uint8_t);
void mudi_leds_toggle_led(uint8_t);
void mudi_leds_all_off(void);
void mudi_leds_all_on(void);
void mudi_leds_set_brightness(uint8_t lum);

#endif /* MODULES_LEDS_LEDS_H_ */

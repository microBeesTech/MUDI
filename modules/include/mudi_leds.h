/*
 * leds.h
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#ifndef MODULES_LEDS_LEDS_H_
#define MODULES_LEDS_LEDS_H_

#define LED_STATUS_OFF                      0U
#define LED_STATUS_ON                       1U
#define LED_STATUS_BLINK_2		            2U
#define LED_STATUS_BLINK_4		            4U
#define LED_STATUS_BLINK_8		            8U
#define LED_STATUS_BLINK_16		            16U
#define LED_STATUS_BLINK_32		            32U

#define MAX_LEDS_NUM						32U

#define LEDS_POLARITY_HIGH					0U
#define LEDS_POLARITY_LOW					1U

typedef struct {
	uint32_t leds_status;
	uint8_t leds_ticks;
	uint8_t leds_mode[MAX_LEDS_NUM];
	uint8_t leds_history_mode[MAX_LEDS_NUM];
	time_msecs_t leds_timing[MAX_LEDS_NUM];
} leds_play_t;

void mudi_leds_init(ioline_t line_CS, ioline_t line_SDO, ioline_t line_SCLK, ioline_t line_OE, uint8_t leds_polarity);
void mudi_leds_start(void);
void mudi_leds_drive_led(uint8_t, uint8_t);
void mudi_leds_restore_led(uint8_t);
void mudi_leds_toggle_led(uint8_t);
void mudi_leds_all_off(void);
void mudi_leds_all_on(void);
void mudi_leds_set_luminosity(uint8_t lum);

#endif /* MODULES_LEDS_LEDS_H_ */

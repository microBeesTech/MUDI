/*
 * mudi_leds.h
 *
 *  Created on: 05/nov/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_LEDS_MUDI_LEDS_H_
#define MUDI_MODULES_INCLUDE_LEDS_MUDI_LEDS_H_

#define LED_STATUS_OFF                      0U
#define LED_STATUS_ON                       1U
#define LED_STATUS_NO_BLINK		            0U
#define LED_STATUS_BLINK_2		            2U
#define LED_STATUS_BLINK_4		            4U
#define LED_STATUS_BLINK_8		            8U
#define LED_STATUS_BLINK_16		            16U
#define LED_STATUS_BLINK_32		            32U

#define MAX_LEDS_NUM						128U

#define LEDS_POLARITY_HIGH					0U
#define LEDS_POLARITY_LOW					1U

typedef struct {
	uint8_t leds_status[MAX_LEDS_NUM / 8];
	uint8_t leds_device_address;
	uint8_t leds_ticks;
	uint8_t leds_mode[MAX_LEDS_NUM];
	uint8_t leds_history_mode[MAX_LEDS_NUM];
	time_msecs_t leds_timing[MAX_LEDS_NUM];
	uint8_t red[MAX_LEDS_NUM];
	uint8_t green[MAX_LEDS_NUM];
	uint8_t blue[MAX_LEDS_NUM];
	uint8_t brightness[MAX_LEDS_NUM];
} leds_play_t;

#endif /* MUDI_MODULES_INCLUDE_LEDS_MUDI_LEDS_H_ */

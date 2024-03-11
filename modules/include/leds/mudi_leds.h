/*
 * mudi_leds.h
 *
 *  Created on: 05/nov/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_LEDS_MUDI_LEDS_H_
#define MUDI_MODULES_INCLUDE_LEDS_MUDI_LEDS_H_

#define LED_MODE_OFF             		0U
#define LED_MODE_ON             		1U
#define LED_MODE_PULSE							2U
#define LED_MODE_BLINK		      		3U
#define LED_MODE_FIXED		      		4U
#define LED_MODE_ONESHOT          	5U

#define LED_PERIOD_2		            2U
#define LED_PERIOD_4		            4U
#define LED_PERIOD_8		            8U
#define LED_PERIOD_16		            16U
#define LED_PERIOD_24		            24U
#define LED_PERIOD_32		            32U

#define MAX_LEDS_NUM								128U

#define LEDS_POLARITY_HIGH					0U
#define LEDS_POLARITY_LOW					1U

typedef struct {
	uint32_t beat_period_ms;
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
	uint8_t history_brightness[MAX_LEDS_NUM];
	int8_t period[MAX_LEDS_NUM];
} leds_play_t;

#endif /* MUDI_MODULES_INCLUDE_LEDS_MUDI_LEDS_H_ */

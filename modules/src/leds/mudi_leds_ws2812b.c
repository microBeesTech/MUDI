/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

leds_play_t lpws;

/* --- PRIVATE CONSTANTS ---------------------------------------------------- */
#define WS2812_RESET_BIT_N      (90)
#define WS2812_COLOR_BIT_N      (WS2812_LED_N * 24)            				/**< Number of data bits */
#define WS2812_BIT_N            (WS2812_COLOR_BIT_N + WS2812_RESET_BIT_N)   /**< Total number of bits in a frame */

#define WS2812_DUTYCYCLE_0      (WS2812_PWM_FREQUENCY/(1000000000/300))
#define WS2812_DUTYCYCLE_1      (WS2812_PWM_FREQUENCY/(1000000000/600))

#define WS2812_BIT(led, byte, bit)          (24*(led) + 8*(byte) + (7 - (bit)))
#define WS2812_RED_BIT(led, bit)            WS2812_BIT((led), 0, (bit))
#define WS2812_GREEN_BIT(led, bit)          WS2812_BIT((led), 1, (bit))
#define WS2812_BLUE_BIT(led, bit)           WS2812_BIT((led), 2, (bit))

/* --- PRIVATE VARIABLES ---------------------------------------------------- */
static uint32_t mudi_leds_ws2812_frame_buffer[WS2812_BIT_N + 1]; /**< Buffer for a frame */
static const stm32_dma_stream_t *dma;

static THD_WORKING_AREA(leds_ws2812b_blink_thread_wa, 512);
static THD_FUNCTION( leds_ws2812b_blink_thread, arg) {
	(void)arg;
	chRegSetThreadName("leds_ws2812b_blink_thread");

	while (1) {
		time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
		time_msecs_t delta;

		for (uint8_t y = 0; y < WS2812_LED_N; y++) {
			switch (lpws.leds_mode[y]) {
			case (LED_MODE_BLINK): {
				delta = lpws.bar_period_ms / lpws.period[y];
				if (now - lpws.leds_timing[y] > delta) {
					mudi_leds_ws2812b_toggle_led(y);
					lpws.leds_timing[y] = now;
				}
				break;
			}
			case (LED_MODE_PULSE): {
				delta = (lpws.bar_period_ms / lpws.leds_mode[y]) / 10;
				if (now - lpws.leds_timing[y] > delta) {
					mudi_leds_ws2812b_dimmer_led(y);
					lpws.leds_timing[y] = now;
				}
				break;
			}
			}

		}
		chThdSleepMilliseconds(50);
	}
}

void mudi_leds_ws2812b_toggle_led(uint8_t led_num) {
	uint8_t position = led_num / 8;

	uint8_t old_val = (lpws.leds_status[position] >> (led_num % 8)) & 0x01;

	if (old_val == LED_MODE_ON) {
		mudi_leds_ws2812b_write_led(led_num, LED_MODE_OFF);
	}
	else {
		mudi_leds_ws2812b_write_led(led_num, LED_MODE_ON);
	}
}

void mudi_leds_ws2812b_dimmer_led(uint8_t led_num) {
	uint8_t actualBrightness = lpws.brightness[led_num];
	uint8_t oldBrightness = lpws.history_brightness[led_num];

	uint8_t newBrightness = 0;

	if(actualBrightness == 45) {
		newBrightness = actualBrightness - 8;
		lpws.history_brightness[led_num] = 45;
	} else if(actualBrightness == 25){
		newBrightness = actualBrightness + 8;
		lpws.history_brightness[led_num] = 5;
	} else {
		if(oldBrightness == 45) {
			newBrightness = actualBrightness - 8;
		} else {
			newBrightness = actualBrightness + 8;
		}
	}

	mudi_leds_ws2812b_configure_led(led_num, lpws.red[led_num], lpws.green[led_num], lpws.blue[led_num], newBrightness, lpws.period[led_num], lpws.leds_mode[led_num]);
	mudi_leds_ws2812b_write_led(led_num, LED_MODE_ON);
}

void mudi_leds_ws2812b_set_period(uint32_t period_ms) {
	lpws.bar_period_ms = period_ms;
}

/* --- PUBLIC FUNCTIONS ----------------------------------------------------- */
void mudi_leds_ws2812b_init() {
	// Initialize led frame buffer
	uint32_t i = 0;
	lpws.bar_period_ms = 1000; //Default to 1 sec

	for (i = 0; i < WS2812_COLOR_BIT_N; i++) {
		mudi_leds_ws2812_frame_buffer[i] = WS2812_DUTYCYCLE_0;   								// All color bits are zero duty cycle
	}
	for (i = 0; i < WS2812_RESET_BIT_N; i++) {
		mudi_leds_ws2812_frame_buffer[i + WS2812_COLOR_BIT_N] = 0;                    		// All reset bits are zero
	}

	// Configure DMA
	dma = dmaStreamAlloc(WS2812_DMA_STREAM, 10, NULL, NULL);
#if (STM32_DMA_SUPPORTS_DMAMUX == TRUE)
	dmaSetRequestSource(dma, config_ptr->leds_config.leds_pwmDriver_dma_req_source);
#endif
	dmaStreamSetPeripheral(dma, &(config_ptr->leds_config.leds_pwmDriver->tim->CCR[WS2812_TIM_CH_NUM]));
	dmaStreamSetMemory0(dma, mudi_leds_ws2812_frame_buffer);
	dmaStreamSetTransactionSize(dma, WS2812_BIT_N);                    		//WS2812_BIT_N

	dmaStreamSetMode(dma, STM32_DMA_CR_DIR_M2P | STM32_DMA_CR_PSIZE_WORD | STM32_DMA_CR_MSIZE_WORD | STM32_DMA_CR_MINC | STM32_DMA_CR_PL(3) | STM32_DMA_CR_CIRC);
}

void mudi_leds_ws2812b_start(void) {
	//pwmStart(config_ptr->leds_config.leds_pwmDriver, &ws2812_pwm_config);
	pwmEnableChannel(config_ptr->leds_config.leds_pwmDriver, config_ptr->leds_config.leds_pwmDriver_channel, 0);

	// Start DMA
	dmaStreamEnable(dma);

	//Starts the i2c thread (with aquire/release bus)
	chThdCreateStatic(leds_ws2812b_blink_thread_wa, sizeof(leds_ws2812b_blink_thread_wa), NORMALPRIO + 1, leds_ws2812b_blink_thread, NULL);
}

void mudi_leds_ws2812b_configure_led(uint32_t led_number, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness, uint8_t period, uint8_t mode) {
	if (led_number >= WS2812_LED_N)
		return WS2812_LED_INVALID;

	if (brightness > 45)
		brightness = 45;

	lpws.red[led_number] = r;
	lpws.green[led_number] = g;
	lpws.blue[led_number] = b;
	lpws.brightness[led_number] = brightness;
	if((brightness == 45) || (brightness == 5)) {
		lpws.history_brightness[led_number] = brightness;
	}
	if(period > 0) {
		lpws.period[led_number] = period;
	}
	lpws.leds_history_mode[led_number] = lpws.leds_mode[led_number];
	lpws.leds_mode[led_number] = mode;
}

mudi_leds_ws2812b_err_t mudi_leds_ws2812b_write_led(uint32_t led_number, uint8_t on_off) {
	// Check for valid LED
	if (led_number >= WS2812_LED_N)
		return WS2812_LED_INVALID;

	float angle = 90 - lpws.brightness[led_number];
	angle = angle * PI / 180;

	uint8_t r = lpws.red[led_number] * on_off / tan(angle);
	uint8_t g = lpws.green[led_number] * on_off / tan(angle);
	uint8_t b = lpws.blue[led_number] * on_off / tan(angle);

	for (uint8_t bit = 0; bit < 8; bit++) {
		mudi_leds_ws2812_frame_buffer[WS2812_RED_BIT(led_number, bit)] = ((r >> bit) & 0x01) ? WS2812_DUTYCYCLE_1 : WS2812_DUTYCYCLE_0;
		mudi_leds_ws2812_frame_buffer[WS2812_GREEN_BIT(led_number, bit)] = ((g >> bit) & 0x01) ? WS2812_DUTYCYCLE_1 : WS2812_DUTYCYCLE_0;
		mudi_leds_ws2812_frame_buffer[WS2812_BLUE_BIT(led_number, bit)] = ((b >> bit) & 0x01) ? WS2812_DUTYCYCLE_1 : WS2812_DUTYCYCLE_0;
	}

	//Update status
	uint8_t position = led_number / 8;
	if (on_off > 0) {
		lpws.leds_status[position] = (1 << (led_number % 8)) | lpws.leds_status[position];
	}
	else {
		lpws.leds_status[position] = (~(1 << (led_number % 8))) & lpws.leds_status[position];
	}

	lpws.leds_timing[led_number] = chTimeI2MS(chVTGetSystemTimeX());

	// Success
	return WS2812_SUCCESS;
}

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
static THD_FUNCTION(leds_ws2812b_blink_thread, arg) {
	(void)arg;
	chRegSetThreadName("leds_ws2812b_blink_thread");

	while (1) {
		time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
		time_msecs_t delta;

		for (uint8_t y = 0; y < WS2812_LED_N; y++) {
			if(lpws.period[y] < 0) {
				delta = lpws.beat_period_ms * (-1.0f * lpws.period[y]);
			} else {
				delta = lpws.beat_period_ms / lpws.period[y];
			}


			switch (lpws.leds_mode[y]) {
			case (LED_MODE_BLINK): {
				if (now - lpws.leds_timing[y] > delta) {
					mudi_leds_ws2812b_toggle_led(y);
					lpws.leds_timing[y] = now;
				}
				break;
			}
			case (LED_MODE_PULSE): {
				delta = (delta / 2) / MUDI_LEDS_THREAD_PERIOD_MS;
				if (now - lpws.leds_timing[y] > delta) {
					float dimmer_amount = (MUDI_LEDS_MAXIMUM_BRIGHTNESS - MUDI_LEDS_MINIMUM_BRIGHTNESS) / (delta * 1.0f);
					if(dimmer_amount < 1) dimmer_amount = 1;
					mudi_leds_ws2812b_pulse_led(y, (uint8_t) dimmer_amount);
					lpws.leds_timing[y] = now;
				}
				break;
			}
			case (LED_MODE_ONESHOT): {
				if (now - lpws.leds_timing[y] > delta) {
					mudi_leds_ws2812b_write_led(y, LED_MODE_OFF);
					lpws.leds_timing[y] = now;
				}
				break;
			}
			}

		}
		chThdSleepMilliseconds(MUDI_LEDS_THREAD_PERIOD_MS);
	}
}

static void dmaCompleteCallback(void *p, uint32_t flags) {
    (void)p;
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

void mudi_leds_ws2812b_pulse_led(uint8_t led_num, uint8_t dimmer_amount) {
	uint8_t actualBrightness = lpws.brightness[led_num];
	uint8_t oldBrightness = lpws.history_brightness[led_num];

	uint8_t newBrightness = 0;

	if(actualBrightness == MUDI_LEDS_MAXIMUM_BRIGHTNESS) {
		newBrightness = actualBrightness - dimmer_amount;
		lpws.history_brightness[led_num] = MUDI_LEDS_MAXIMUM_BRIGHTNESS;
	} else if(actualBrightness == MUDI_LEDS_MINIMUM_BRIGHTNESS){
		newBrightness = actualBrightness + dimmer_amount;
		lpws.history_brightness[led_num] = MUDI_LEDS_MINIMUM_BRIGHTNESS;
	} else {
		if(oldBrightness == MUDI_LEDS_MAXIMUM_BRIGHTNESS) {
			newBrightness = actualBrightness - dimmer_amount;
		} else {
			newBrightness = actualBrightness + dimmer_amount;
		}
	}
	if(newBrightness > MUDI_LEDS_MAXIMUM_BRIGHTNESS) newBrightness = MUDI_LEDS_MAXIMUM_BRIGHTNESS;
	if(newBrightness < MUDI_LEDS_MINIMUM_BRIGHTNESS) newBrightness = MUDI_LEDS_MINIMUM_BRIGHTNESS;

	mudi_leds_ws2812b_configure_led(led_num, lpws.red[led_num], lpws.green[led_num], lpws.blue[led_num], newBrightness, lpws.period[led_num], lpws.leds_mode[led_num]);
	mudi_leds_ws2812b_write_led(led_num, LED_MODE_ON);
}

void mudi_leds_ws2812b_dimmer_led(uint8_t led_num, uint8_t dimmer_direction, uint8_t dimmer_amount) {
	uint8_t actualBrightness = lpws.brightness[led_num];
	uint8_t newBrightness = 0;

	if(dimmer_direction == MUDI_LEDS_DIMMER_UP) {
		if(actualBrightness < 45) {
			newBrightness = actualBrightness + dimmer_amount;
		}
		if(newBrightness > 45) newBrightness = 45;
	} else {
		if(actualBrightness > 25) {
			newBrightness = actualBrightness - dimmer_amount;
		}
		if(newBrightness < 25) newBrightness = 25;
	}

	mudi_leds_ws2812b_configure_led(led_num, lpws.red[led_num], lpws.green[led_num], lpws.blue[led_num], newBrightness, lpws.period[led_num], lpws.leds_mode[led_num]);
	mudi_leds_ws2812b_write_led(led_num, LED_MODE_ON);
}

void mudi_leds_ws2812b_set_period(uint32_t period_ms) {
	lpws.beat_period_ms = period_ms;
}

/* --- PUBLIC FUNCTIONS ----------------------------------------------------- */
void mudi_leds_ws2812b_init() {
	// Initialize led frame buffer
	uint32_t i = 0;
	lpws.beat_period_ms = 500; //Default to 120 bpm (60/120)

	for (i = 0; i < WS2812_COLOR_BIT_N; i++) {
		mudi_leds_ws2812_frame_buffer[i] = WS2812_DUTYCYCLE_0;   								// All color bits are zero duty cycle
	}
	for (i = 0; i < WS2812_RESET_BIT_N; i++) {
		mudi_leds_ws2812_frame_buffer[i + WS2812_COLOR_BIT_N] = 0;                    		// All reset bits are zero
	}

	// Configure DMA
	dma = dmaStreamAlloc(WS2812_DMA_STREAM, 10, dmaCompleteCallback, NULL);

#if (STM32_DMA_SUPPORTS_DMAMUX == TRUE)
	dmaSetRequestSource(dma, config_ptr->leds_config.leds_pwmDriver_dma_req_source);
#endif
	dmaStreamSetPeripheral(dma, &(config_ptr->leds_config.leds_pwmDriver->tim->CCR[config_ptr->leds_config.leds_pwmDriver_channel]));
	dmaStreamSetMemory0(dma, mudi_leds_ws2812_frame_buffer);
	dmaStreamSetTransactionSize(dma, WS2812_BIT_N);

	dmaStreamSetMode(dma,
									 STM32_DMA_CR_DIR_M2P |
									 STM32_DMA_CR_PSIZE_WORD | STM32_DMA_CR_MSIZE_WORD |
									 STM32_DMA_CR_MINC |
									 STM32_DMA_CR_PL(3) |
									 STM32_DMA_CR_CIRC | STM32_DMA_CR_CHSEL(WS2812_DMA_CHANNEL));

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
		brightness = 10;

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

mudi_leds_ws2812b_err_t mudi_leds_ws2812b_write_led(uint32_t led_index, uint8_t on_off) {
	// Check for valid LED
	uint8_t led_number = config_ptr->leds_config.leds_order[led_index];
	if (led_number >= WS2812_LED_N)
		return WS2812_LED_INVALID;

	uint8_t r,g,b;

	if(on_off) {
		float angle = 90 - lpws.brightness[led_number];
		angle = angle * PI / 180;

		r = lpws.red[led_number] * on_off / tan(angle);
		g = lpws.green[led_number] * on_off / tan(angle);
		b = lpws.blue[led_number] * on_off / tan(angle);
	} else {
		r = 0;
		g = 0;
		b = 0;
		lpws.leds_mode[led_number] = LED_MODE_OFF;
	}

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

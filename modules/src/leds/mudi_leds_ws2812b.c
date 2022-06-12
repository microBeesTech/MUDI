/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

//#define WS2812_LED_N    32 // Number of LEDs

/* --- PRIVATE CONSTANTS ---------------------------------------------------- */
//#define WS2812_DMA_STREAM 		STM32_DMA_STREAM_ID_ANY
//#define WS2812_PWM_FREQUENCY    (STM32_TIMCLK1)                 	/**< Clock frequency of PWM */
//#define WS2812_PWM_PERIOD       (WS2812_PWM_FREQUENCY/1000000)   	/**< Clock period in ticks. 1 / 1MHz = 1 uS (as per datasheet) */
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
static const stm32_dma_stream_t* dma;

/* --- PUBLIC FUNCTIONS ----------------------------------------------------- */
void mudi_leds_ws2812b_init() {
	// Initialize led frame buffer
	uint32_t i = 0;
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
}

mudi_leds_ws2812b_err_t mudi_leds_ws2812b_write_led(uint32_t led_number, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
	// Check for valid LED
	if (led_number >= WS2812_LED_N)
		return WS2812_LED_INVALID;

	if (brightness > 45)
		brightness = 45;


	float angle = 90 - brightness;
	angle = angle * PI / 180;

	r = r / tan(angle);
	g = g / tan(angle);
	b = b / tan(angle);

	for (uint8_t bit = 0; bit < 8;
			bit++
			) {
				mudi_leds_ws2812_frame_buffer[WS2812_RED_BIT(led_number, bit)] = ((r >> bit) & 0x01) ? WS2812_DUTYCYCLE_1 : WS2812_DUTYCYCLE_0;
				mudi_leds_ws2812_frame_buffer[WS2812_GREEN_BIT(led_number, bit)] = ((g >> bit) & 0x01) ? WS2812_DUTYCYCLE_1 : WS2812_DUTYCYCLE_0;
				mudi_leds_ws2812_frame_buffer[WS2812_BLUE_BIT(led_number, bit)] = ((b >> bit) & 0x01) ? WS2812_DUTYCYCLE_1 : WS2812_DUTYCYCLE_0;
			}

			// Success
			return WS2812_SUCCESS;
		}

#ifndef MODULES_LEDS_WS2812B_H_
#define MODULES_LEDS_WS2812B_H_

#define PI	3.14159265

typedef enum {
    WS2812_SUCCESS      = 0x00,     /**< Operation completeed successfully */
    WS2812_LED_INVALID,             /**< Attempted to index an invalid LED (@ref WS2812_N_LEDS) */
    MAX_WS2812_ERR,                 /**< Total number of possible error codes */
    WS2812_ERR_INVALID              /**< Invalid error value */
} mudi_leds_ws2812b_err_t;

void mudi_leds_ws2812b_init(void);
void mudi_leds_ws2812b_start(void);
void mudi_leds_ws2812b_configure_led(uint32_t led_number, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness, uint8_t period, uint8_t mode);
mudi_leds_ws2812b_err_t mudi_leds_ws2812b_write_led(uint32_t led_number, uint8_t on_off);
void mudi_leds_ws2812b_toggle_led(uint8_t);
void mudi_leds_ws2812b_dimmer_led(uint8_t);
void mudi_leds_ws2812b_set_period(uint32_t period_ms);


#endif /* MODULES_LEDS_WS2812B_H_ */

/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;
leds_play_t lp;

static virtual_timer_t led_vt;
static virtual_timer_t leds_dimmer_vt;

void _ShiftBytes(void);
void _Latch(void);
uint8_t leds_dimmer_period = 0;
uint8_t leds_dimmer_counter = 0;

/*
 * Per-LED dim exemption.
 *
 * The OE pin of the 595 chain is common to every output, so a "this LED must stay at full
 * brightness while the others dim" request cannot be served by gating OE. When at least one
 * LED is marked exempt the dimmer therefore stops blanking through OE and time-multiplexes
 * two frames inside the same PWM window instead: the complete frame during the ON slice, and
 * an exempt-only frame (every other LED forced to its OFF encoding) for the rest of the
 * window. The non-exempt LEDs keep exactly the duty they had before (1/leds_dimmer_period);
 * the exempt ones are lit for the whole window. With no exemption set, the original
 * OE-blanking path below runs untouched, so products that never call
 * mudi_leds_set_dim_exempt() are bit-identical to before.
 */
static uint8_t leds_dim_exempt[MAX_LEDS_NUM / 8];
static uint8_t leds_dim_exempt_any = 0;
static uint8_t leds_dim_frame_masked = 0;	/* frame currently latched: 1 = exempt-only */
static uint8_t leds_dim_tick = 0;			/* position inside the PWM window, in 200us ticks */
static uint8_t leds_dim_on_ticks = 1;		/* length of the ON slice, in ticks */
static uint8_t leds_dim_window = 0;			/* length of the whole window, in ticks */

/*
 * Window scaling factor per dimmer period: the window lasts K*period ticks with a K-tick ON
 * slice, so the duty stays exactly 1/period while the frame rate stays bounded (~420-715 Hz).
 * Without it a bright setting (period 2 = 50%) would re-shift the chain every 400 us.
 */
static const uint8_t leds_dim_k_lut[13] = { 1, 1, 6, 4, 3, 2, 2, 1, 1, 1, 1, 1, 1 };

static void _ShiftFrame(uint8_t exempt_only);

void leds_dimmer_cb(void);
void led_cb(void);

void led_cb(void) {
	uint8_t y;

	time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
	time_msecs_t delta;

	for (y = 0; y < config_ptr->leds_config.leds_num; y++) {
		if (lp.leds_mode[y] != LED_MODE_ON && lp.leds_mode[y] != LED_MODE_OFF) {
			delta = 1000 / lp.leds_mode[y];
			if (now - lp.leds_timing[y] > delta) {
				mudi_leds_toggle_led(y);
				lp.leds_timing[y] = now;
			}
		}
	}

	chSysLockFromISR();

	//Re-latch the sub-frame that is currently being displayed, so this periodic refresh
	//never overwrites the exempt-only frame while the dimmer is inside its OFF slice.
	_ShiftFrame(leds_dim_frame_masked);
	_Latch();
	chVTSetI(&led_vt, chTimeMS2I(10), (vtfunc_t)led_cb, NULL);
	chSysUnlockFromISR();

}

void leds_dimmer_cb() {
	chSysLockFromISR();

	if (!leds_dim_exempt_any) {
		//No exemption requested: original OE-blanking dimmer.
		if (leds_dimmer_period) {
			if (leds_dimmer_counter % leds_dimmer_period) {
				palSetLine(config_ptr->leds_config.leds_line_OE);
			}
			else {
				palClearLine(config_ptr->leds_config.leds_line_OE);
			}
			leds_dimmer_counter++;
		}
		else {
			//MAX luminosity
			palClearLine(config_ptr->leds_config.leds_line_OE);
		}
	}
	else if (leds_dimmer_period > 1) {
		//Exemption active: dim through the data instead of OE, so the exempt LEDs can stay
		//lit while the others are blanked. OE is left enabled for the whole window.
		if (leds_dim_tick == 0) {
			uint8_t period = leds_dimmer_period;

			if (period > 12) {
				period = 12;
			}

			leds_dim_on_ticks = leds_dim_k_lut[period];
			leds_dim_window = leds_dim_on_ticks * period;

			if (leds_dim_frame_masked) {
				_ShiftFrame(0);
				_Latch();
				leds_dim_frame_masked = 0;
			}

			palClearLine(config_ptr->leds_config.leds_line_OE);
		}
		else if (leds_dim_tick == leds_dim_on_ticks) {
			_ShiftFrame(1);
			_Latch();
			leds_dim_frame_masked = 1;
		}

		leds_dim_tick++;

		if (leds_dim_tick >= leds_dim_window) {
			leds_dim_tick = 0;
		}
	}
	else {
		//MAX luminosity: nothing to dim, keep the complete frame on.
		if (leds_dim_frame_masked) {
			_ShiftFrame(0);
			_Latch();
			leds_dim_frame_masked = 0;
		}

		palClearLine(config_ptr->leds_config.leds_line_OE);
		leds_dim_tick = 0;
	}

	chVTSetI(&leds_dimmer_vt, chTimeUS2I(200), (vtfunc_t)leds_dimmer_cb, NULL);
	chSysUnlockFromISR();
}

void mudi_leds_init() {
	//config_ptr->leds_config.led_time = chTimeMS2I(10);

	if (config_ptr->leds_config.leds_num > MAX_LEDS_NUM) {
		config_ptr->leds_config.leds_num = MAX_LEDS_NUM;
	}

	config_ptr->leds_config.leds_brightness = 127;

	chVTObjectInit(&led_vt);
}

void mudi_leds_start() {
	mudi_leds_all_off();

	//Enable output
	palClearLine(config_ptr->leds_config.leds_line_OE);
	_ShiftBytes();
	_Latch();

	chVTSet(&led_vt, chTimeMS2I(10), (vtfunc_t)led_cb, NULL);

	//Dimmer timer
	chVTSet(&leds_dimmer_vt, chTimeMS2I(1), (vtfunc_t)leds_dimmer_cb, NULL);
}

void mudi_leds_restore_led(uint8_t led_num) {
	lp.leds_mode[led_num] = lp.leds_history_mode[led_num];

	if (lp.leds_mode[led_num] == LED_MODE_ON || lp.leds_mode[led_num] == LED_MODE_OFF) {
		mudi_leds_drive_led(led_num, lp.leds_mode[led_num]);
	}
}

void mudi_leds_toggle_led(uint8_t led_num) {
	if (lp.leds_mode[led_num] == LED_MODE_ON) {
		mudi_leds_drive_led(led_num, LED_MODE_OFF);
	}
	else {
		mudi_leds_drive_led(led_num, LED_MODE_ON);
	}
}

void mudi_leds_all_off() {
	for (uint8_t y = 0; y < config_ptr->leds_config.leds_num; y++) {
		mudi_leds_drive_led(y, LED_MODE_OFF);
	}
}

void mudi_leds_all_on() {
	for (uint8_t y = 0; y < config_ptr->leds_config.leds_num; y++) {
		mudi_leds_drive_led(y, LED_MODE_ON);
	}
}

void mudi_leds_drive_led(uint8_t led_num, uint8_t led_val) {
	uint8_t position = led_num / 8;

	if (config_ptr->leds_config.leds_polarity == LEDS_POLARITY_HIGH) {
		if (!led_val) {
			lp.leds_status[position] = (~(1 << (led_num % 8))) & lp.leds_status[position];
		}
		else {
			lp.leds_status[position] = (1 << (led_num % 8)) | lp.leds_status[position];
		}
	}
	else {
		if (led_val) {
			lp.leds_status[position] = (~(1 << (led_num % 8))) & lp.leds_status[position];
		}
		else {
			lp.leds_status[position] = (1 << (led_num % 8)) | lp.leds_status[position];
		}
	}

	lp.leds_history_mode[led_num] = lp.leds_mode[led_num];
	lp.leds_mode[led_num] = led_val;
	lp.leds_timing[led_num] = chTimeI2MS(chVTGetSystemTimeX());
}

static void _ShiftFrame(uint8_t exempt_only) {
	//leds_chain_bytes bytes (or the whole buffer when the product does not declare a chain
	//length). The last byte shifted out is the one that ends up in the first device of the
	//chain, so shifting fewer bytes keeps the LED-to-output mapping identical.

	uint8_t i;
	uint8_t chain = config_ptr->leds_config.leds_chain_bytes;

	if ((chain == 0) || (chain > (MAX_LEDS_NUM / 8))) {
		chain = MAX_LEDS_NUM / 8;
	}

	/* precondition: latch pin, data pin and clock pin are all low */
	palClearLine(config_ptr->leds_config.leds_line_CS);
	palClearLine(config_ptr->leds_config.leds_line_SDO);
	palClearLine(config_ptr->leds_config.leds_line_SCLK);

	for (uint8_t y = 0; y < chain; y++) {
		uint8_t idx = chain - y - 1;
		uint8_t val = lp.leds_status[idx];

		if (exempt_only) {
			/* Force every non-exempt LED to its OFF encoding for this sub-frame. */
			if (config_ptr->leds_config.leds_polarity == LEDS_POLARITY_HIGH) {
				val &= leds_dim_exempt[idx];
			}
			else {
				val |= (uint8_t)(~leds_dim_exempt[idx]);
			}
		}

		for (i = 0; i < 8; i++) { /* shift all the 8 bits */
			/* put data bit */
			if ((val << i) & 0x80) { /* LSB bit first */
				palClearLine(config_ptr->leds_config.leds_line_SDO);
			}
			else {
				palSetLine(config_ptr->leds_config.leds_line_SDO);
			}
			palSetLine(config_ptr->leds_config.leds_line_SCLK); /* CLK high: data gets transfered into memory */
			palSetLine(config_ptr->leds_config.leds_line_SDO); /* data line low */
			palClearLine(config_ptr->leds_config.leds_line_SCLK); /* CLK high: data gets transfered into memory */
		}
	}

}

void _ShiftBytes() {
	_ShiftFrame(0);
}

void _Latch(void) {
	/* send a latch pulse to show the data on the output pins */
	palSetLine(config_ptr->leds_config.leds_line_CS); /* set latch to high */
	palClearLine(config_ptr->leds_config.leds_line_CS); /* set latch to low */
}

void mudi_leds_set_brightness(uint8_t lum) {
	if (lum > 127)
		lum = 127;

	config_ptr->leds_config.leds_brightness = lum;

	lum = lum / 10;
	leds_dimmer_period = 12 - lum;
}

void mudi_leds_set_dim_exempt(uint8_t led_num, uint8_t exempt) {
	if (led_num >= MAX_LEDS_NUM) {
		return;
	}

	uint8_t pos = led_num / 8;
	uint8_t bit = (uint8_t)(1 << (led_num % 8));

	if (exempt) {
		leds_dim_exempt[pos] |= bit;
	}
	else {
		leds_dim_exempt[pos] &= (uint8_t)(~bit);
	}

	uint8_t any = 0;

	for (uint8_t y = 0; y < (MAX_LEDS_NUM / 8); y++) {
		any |= leds_dim_exempt[y];
	}

	leds_dim_exempt_any = (any != 0);

	//Restart the PWM window and drop the masked marker: the complete frame is re-latched by
	//the next dimmer tick (or by led_cb) with the updated mask.
	leds_dim_frame_masked = 0;
	leds_dim_tick = 0;
}

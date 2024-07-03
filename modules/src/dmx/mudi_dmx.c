#include "mudi.h"

extern mudi_config_t *config_ptr;

UARTConfig uart_cfg = {
  NULL,
  NULL,
  NULL,
  NULL,
  NULL,
  NULL,
  250000,
  0,
  USART_CR2_LINEN | USART_CR2_STOP_1,
  0
};

static uint8_t dmx_universe_buffer[512]; /**< Buffer for a dmx universe */

uint8_t dmx_state_counter;
uint8_t dmx_state;
uint16_t dmx_transmitting_channel;

#if 0
#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
static void gpt_dmx_send_cb(GPTDriver *gptp) {
	(void) gptp;

	chSysLockFromISR();

	switch(dmx_state) {
	case(DMX_STATE_SPACE_FOR_BREAK): {
		if(dmx_state_counter == DMX_BREAK_LENGTH) {
			dmx_state_counter = 0;
			dmx_state = DMX_STATE_MARK_AFTER_BREAK;
		} else {
			palClearLine(config_ptr->dmx_config.dmx_tx_line);
			dmx_state_counter++;
		}
		break;
	}
	case(DMX_STATE_MARK_AFTER_BREAK): {
		if(dmx_state_counter == DMX_MARK_AFTER_BREAK_LENGTH) {
			dmx_state_counter = 0;
			dmx_state = DMX_STATE_DATA_CHANNEL;
		} else {
			palSetLine(config_ptr->dmx_config.dmx_tx_line);
			dmx_state_counter++;
		}
		break;
	}
	case(DMX_STATE_DATA_CHANNEL): {
		if(dmx_state_counter == 12) {
			dmx_state_counter = 0;
			dmx_transmitting_channel++;
			if(dmx_transmitting_channel == 512) {
				dmx_state = DMX_STATE_SPACE_FOR_BREAK;
				dmx_transmitting_channel = 0;
			}
		} else {
			switch(dmx_state_counter) {
			case(0): {
				//Start Time (1 slot)
				palClearLine(config_ptr->dmx_config.dmx_tx_line);
				break;
			}
			case 1 ... 8: {
				//palWriteLine(config_ptr->dmx_config.dmx_tx_line, ((dmx_universe_buffer[dmx_transmitting_channel] >> (dmx_state_counter - 1)) & 0x01));
				palSetLine(config_ptr->dmx_config.dmx_tx_line);
				//dmx channel bits
				break;
			}
			case 9 ... 10: {
				//STOP Bits (2 slots)
				palSetLine(config_ptr->dmx_config.dmx_tx_line);
				break;
			}
			case 11 : {
				//MARK TIME BETWEEN SLOTS
				palSetLine(config_ptr->dmx_config.dmx_tx_line);
				break;
			}
			}
			dmx_state_counter++;
		}
		break;
	}
	}

	chSysUnlockFromISR();
}

static const GPTConfig gpt_dmx_timer_cfg = { 1000000, /* timer clock.*/
																						 gpt_dmx_send_cb, /* Timer callback.*/
																						 0, 0 };
#endif
#endif

void mudi_dmx_init() {
	palSetLineMode(config_ptr->dmx_config.dmx_tx_line, PAL_MODE_OUTPUT_PUSHPULL);
	palSetLineMode(config_ptr->dmx_config.dmx_tx_enable_line, PAL_MODE_OUTPUT_PUSHPULL);

	palSetLine(config_ptr->dmx_config.dmx_tx_line);
	palSetLine(config_ptr->dmx_config.dmx_tx_enable_line);

	dmx_state = DMX_STATE_SPACE_FOR_BREAK;
	dmx_state_counter = 0;
	dmx_transmitting_channel = 0;

	mudi_dmx_blackout();
}

void mudi_dmx_start(void) {
#if 0
	#if defined(HAL_USE_GPT) && HAL_USE_GPT == TRUE
	gptStart(config_ptr->dmx_config.gptDriver, &gpt_dmx_timer_cfg);
	gptStartContinuous(config_ptr->dmx_config.gptDriver, 4); //250kHz
#endif
#endif

	uartStart(config_ptr->dmx_config.uartDriver, &uart_cfg);
}

void mudi_dmx_set_channel(uint16_t channel_num, uint8_t channel_value) {
	if(channel_num < 512) {
		dmx_universe_buffer[channel_num] = channel_value;
	}
}

void mudi_dmx_blackout() {
	for (uint16_t i = 0; i < 512; i++) {
		dmx_universe_buffer[i] = 0;
	}
}

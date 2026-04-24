#include "mudi.h"

extern mudi_config_t *config_ptr;

/* ---- TX state ----------------------------------------------------------- */

static uint8_t dmx_buffer[MUDI_DMX_NUM_UNIVERSES][1 + DMX_CHANNELS];
static binary_semaphore_t dmx_tx_sem;
static mutex_t dmx_buffer_mutex;

/* Diagnostic counters (watch in debugger Expressions).
 *  _tx_loop_count     : incremented ad ogni iterazione del ThreadDMX (~33 Hz).
 *  _tx_send_count     : incremented all'inizio di _mudi_dmx_send_frame.
 *  _tx_complete_count : incremented dal callback txend (UART TX terminata).
 * Se loop cresce ma send non cresce → thread bloccato su semaforo.
 * Se send cresce ma complete no → UART TX non termina (DE stuck, RS485 fault). */
volatile uint32_t mudi_dmx_tx_loop_count     = 0;
volatile uint32_t mudi_dmx_tx_send_count     = 0;
volatile uint32_t mudi_dmx_tx_complete_count = 0;

void _mudi_dmx_send_frame(void);

static void _mudi_dmx_txend(UARTDriver *uartp) {
	(void)uartp;
	palClearLine(config_ptr->dmx_config.dmx_tx_line);
	palClearLine(config_ptr->dmx_config.dmx_tx_enable_line);
	mudi_dmx_tx_complete_count++;
	chBSemSignalI(&dmx_tx_sem);
}

static UARTConfig dmx_uart_cfg = {
	.txend2_cb = _mudi_dmx_txend,
	.speed = DMX_BAUDRATE,
	.cr2 = USART_CR2_STOP_1,
	.cr1 = 0,
	.cr3 = 0,
};

/* ---- RX state ----------------------------------------------------------- */

static uint8_t dmx_rx_buf[1 + DMX_CHANNELS];
static volatile bool dmx_rx_frame_valid = false;
static systime_t dmx_rx_last_frame_time = 0;
static volatile bool dmx_rx_receiving = false;

/* RX diagnostic:
 *  _rx_framing_err_count : UART_FRAMING_ERROR (= BREAK DMX visto sul pin RX).
 *  _rx_end_count         : 513 byte completamente ricevuti dopo un BREAK.
 * Se framing=0 → la linea RX del micro non vede break DMX (cable/isolator/DIR).
 * Se framing>0 ma end=0 → BREAK arriva ma i dati no (noisy line, UART err). */
volatile uint32_t mudi_dmx_rx_framing_err_count = 0;
volatile uint32_t mudi_dmx_rx_end_count         = 0;

static void _mudi_dmx_rx_err_cb(UARTDriver *uartp, uartflags_t e) {
	(void)uartp;
	if (e & UART_FRAMING_ERROR) {
		mudi_dmx_rx_framing_err_count++;
		/* BREAK detected: start receiving a new frame */
		dmx_rx_receiving = true;
		uartStartReceiveI(config_ptr->dmx_config.rxUartDriver,
		                  1 + DMX_CHANNELS, dmx_rx_buf);
	}
}

static void _mudi_dmx_rx_end_cb(UARTDriver *uartp) {
	(void)uartp;
	if (dmx_rx_receiving) {
		mudi_dmx_rx_end_count++;
		dmx_rx_frame_valid = true;
		dmx_rx_last_frame_time = chVTGetSystemTimeX();
		dmx_rx_receiving = false;
	}
}

static void _mudi_dmx_rx_char_cb(UARTDriver *uartp, uint16_t c) {
	(void)uartp;
	(void)c;
}

static UARTConfig dmx_rx_uart_cfg = {
	.rxend_cb = _mudi_dmx_rx_end_cb,
	.rxerr_cb = _mudi_dmx_rx_err_cb,
	.rxchar_cb = _mudi_dmx_rx_char_cb,
	.speed = DMX_BAUDRATE,
	.cr2 = USART_CR2_STOP_1,
	.cr1 = 0,
	.cr3 = 0,
};

/* ---- TX thread ---------------------------------------------------------- */

static THD_WORKING_AREA(waThreadDMX, 2048);
static THD_FUNCTION(ThreadDMX, arg) {
	(void)arg;
	chRegSetThreadName("DMX Sender");

	mudi_dmx_init();

	static uint8_t sequence = 1;

	while (true) {
		mudi_dmx_tx_loop_count++;
		_mudi_dmx_send_frame();

		/* TX callback (replaces hardcoded artnetSendDmx) */
		if (config_ptr->dmx_config.tx_callback) {
			for (uint8_t u = 0; u < MUDI_DMX_NUM_UNIVERSES; u++) {
				config_ptr->dmx_config.tx_callback(u, &dmx_buffer[u][1], DMX_CHANNELS);
			}
			if (++sequence == 0) sequence = 1;
		}

		chThdSleepMilliseconds(30);
	}
}

/* ---- TX functions ------------------------------------------------------- */

void mudi_dmx_init(void) {
	chMtxObjectInit(&dmx_buffer_mutex);
	mudi_dmx_blackout();

	palSetLineMode(config_ptr->dmx_config.dmx_tx_line, PAL_MODE_OUTPUT_PUSHPULL);
	palClearLine(config_ptr->dmx_config.dmx_tx_line);

	chBSemObjectInit(&dmx_tx_sem, false);

	for (uint8_t u = 0; u < MUDI_DMX_NUM_UNIVERSES; u++) {
		dmx_buffer[u][0] = 0x00;
	}
}

void mudi_dmx_start(void) {
	if (config_ptr->dmx_config.uartDriver == NULL)
		return;
	uartStop(config_ptr->dmx_config.uartDriver);
	uartStart(config_ptr->dmx_config.uartDriver, &dmx_uart_cfg);
	chThdCreateStatic(waThreadDMX, sizeof(waThreadDMX), NORMALPRIO + 1, ThreadDMX, NULL);
}

void _mudi_dmx_send_frame(void) {
	mudi_dmx_tx_send_count++;
	chBSemWait(&dmx_tx_sem);

	/* Abilita DE del driver RS485 PRIMA del BREAK, altrimenti il driver
	   resta disabilitato durante BREAK+MAB e il framing error non viene
	   propagato al ricevitore sull'altro capo del bus. */
	palSetLine(config_ptr->dmx_config.dmx_tx_enable_line);

	/* BREAK */
	palSetLineMode(config_ptr->dmx_config.dmx_tx_line, PAL_MODE_OUTPUT_PUSHPULL);
	palClearLine(config_ptr->dmx_config.dmx_tx_line);
	chThdSleepMicroseconds(DMX_BREAK_TIME_US);

	/* MAB */
	palSetLine(config_ptr->dmx_config.dmx_tx_line);
	chThdSleepMicroseconds(DMX_MAB_TIME_US);

	/* Switch to UART mode */
	palSetLineMode(config_ptr->dmx_config.dmx_tx_line,
	               PAL_MODE_ALTERNATE(config_ptr->dmx_config.af_num));

	/* Send frame (universe 0 via physical UART) */
	chMtxLock(&dmx_buffer_mutex);
	uartStartSend(config_ptr->dmx_config.uartDriver, sizeof(dmx_buffer[0]), dmx_buffer[0]);
	chMtxUnlock(&dmx_buffer_mutex);
}

void mudi_dmx_set_channel(uint8_t universe, uint8_t is16Bit,
                          uint16_t channel_num, uint16_t fine_channel_num,
                          uint16_t channel_value) {
	if (universe >= MUDI_DMX_NUM_UNIVERSES)
		return;

	chMtxLock(&dmx_buffer_mutex);

	if (channel_num >= DMX_CHANNELS) {
		chMtxUnlock(&dmx_buffer_mutex);
		return;
	}

	if (is16Bit) {
		if (fine_channel_num >= DMX_CHANNELS) {
			chMtxUnlock(&dmx_buffer_mutex);
			return;
		}
		dmx_buffer[universe][1 + channel_num] = (uint8_t)(channel_value >> 8);
		dmx_buffer[universe][1 + fine_channel_num] = (uint8_t)(channel_value & 0xFF);
	} else {
		dmx_buffer[universe][1 + channel_num] = (uint8_t)(channel_value & 0xFF);
	}

	chMtxUnlock(&dmx_buffer_mutex);
}

void mudi_dmx_blackout(void) {
	for (uint8_t u = 0; u < MUDI_DMX_NUM_UNIVERSES; u++) {
		for (uint16_t i = 0; i <= DMX_CHANNELS; i++) {
			dmx_buffer[u][i] = 0;
		}
	}
}

uint16_t mudi_dmx_get_channelValue(uint8_t universe, uint8_t is16Bit,
                                    uint16_t channel_num, uint16_t fine_channel_num) {
	if (universe >= MUDI_DMX_NUM_UNIVERSES)
		return 0;

	if (is16Bit == 1) {
		uint8_t msb = dmx_buffer[universe][1 + channel_num];
		uint8_t lsb = dmx_buffer[universe][1 + fine_channel_num];
		return (uint16_t)((msb << 8) | lsb);
	} else {
		return (uint16_t)dmx_buffer[universe][1 + channel_num];
	}
}

/* ---- RX functions ------------------------------------------------------- */

void mudi_dmx_rx_start(void) {
	if (config_ptr->dmx_config.rxUartDriver == NULL)
		return;

	/* RS485 RE active low = listen mode */
	palSetLineMode(config_ptr->dmx_config.dmx_rx_enable_line, PAL_MODE_OUTPUT_PUSHPULL);
	palClearLine(config_ptr->dmx_config.dmx_rx_enable_line);

	/* Configure RX pin as UART alternate function */
	palSetLineMode(config_ptr->dmx_config.dmx_rx_line,
	               PAL_MODE_ALTERNATE(config_ptr->dmx_config.rx_af_num));

	/* Start UART in receive mode */
	uartStop(config_ptr->dmx_config.rxUartDriver);
	uartStart(config_ptr->dmx_config.rxUartDriver, &dmx_rx_uart_cfg);

	/* Clear buffer */
	memset(dmx_rx_buf, 0, sizeof(dmx_rx_buf));
	dmx_rx_frame_valid = false;
	dmx_rx_receiving = false;
}

uint8_t mudi_dmx_rx_get_channel(uint16_t channel) {
	if (channel >= DMX_CHANNELS)
		return 0;
	return dmx_rx_buf[1 + channel];
}

const uint8_t* mudi_dmx_rx_get_buffer(void) {
	return &dmx_rx_buf[1];
}

bool mudi_dmx_rx_is_active(void) {
	if (!dmx_rx_frame_valid)
		return false;
	return chVTTimeElapsedSinceX(dmx_rx_last_frame_time) < TIME_MS2I(1000);
}

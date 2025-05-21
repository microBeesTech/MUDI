#include "mudi.h"

extern mudi_config_t *config_ptr;

static uint8_t dmx_buffer[1 + DMX_CHANNELS]; // Start code + 512 canali
static binary_semaphore_t dmx_tx_sem;
static uint8_t sequence;
static mutex_t dmx_buffer_mutex;

void _mudi_dmx_send_frame(void);

static void _mudi_dmx_txend(UARTDriver *uartp) {
	(void)uartp;
	palClearLine(config_ptr->dmx_config.dmx_tx_line);
	palClearLine(config_ptr->dmx_config.dmx_tx_enable_line); // DE disattivo

	if (sequence == 0)
		sequence = 1;
	artnetSendDmx("192.168.50.214", 0, &dmx_buffer[1], 512, true, sequence++);

	chBSemSignalI(&dmx_tx_sem); // Segnala al thread
}

UARTConfig dmx_uart_cfg = {.txend2_cb = _mudi_dmx_txend,   // Usata per disattivare il DE
		.speed = DMX_BAUDRATE, .cr2 = USART_CR2_STOP_1, .cr1 = 0, .cr3 = 0, };

static THD_WORKING_AREA(waThreadDMX, 2048);static THD_FUNCTION(ThreadDMX, arg) {

	(void)arg;
	chRegSetThreadName("DMX Sender");

	mudi_dmx_init();

	while (true) {
		_mudi_dmx_send_frame();
		chThdSleepMilliseconds(30);
	}
}

void mudi_dmx_init() {
	chMtxObjectInit(&dmx_buffer_mutex);

	mudi_dmx_blackout();

	// Inizializza GPIO per DE
	palSetLineMode(config_ptr->dmx_config.dmx_tx_line, PAL_MODE_OUTPUT_PUSHPULL);
	palClearLine(config_ptr->dmx_config.dmx_tx_line); // DE disattivo

	// Inizializza semaforo (rilasciato = 0)
	chBSemObjectInit(&dmx_tx_sem, false);

	// Start code = 0
	dmx_buffer[0] = 0x00;

}

void mudi_dmx_start(void) {
	// Avvia USART
	uartStop(config_ptr->dmx_config.uartDriver);
	uartStart(config_ptr->dmx_config.uartDriver, &dmx_uart_cfg);
	chThdCreateStatic(waThreadDMX, sizeof(waThreadDMX), NORMALPRIO + 1, ThreadDMX, NULL);
}

void _mudi_dmx_send_frame(void) {
	// 1. Aspetta eventuale invio precedente (non bloccante se già segnalato)
	chBSemWait(&dmx_tx_sem);

	// 2. Configura la porta TX in modalita GPIO PUSHPULL per mandare BREAK e MAB
	palSetLineMode(config_ptr->dmx_config.dmx_tx_line, PAL_MODE_OUTPUT_PUSHPULL);

	// 3. BREAK
	palClearLine(config_ptr->dmx_config.dmx_tx_line);
	chThdSleepMicroseconds(DMX_BREAK_TIME_US);

	// 4. MAB
	palSetLine(config_ptr->dmx_config.dmx_tx_line);
	chThdSleepMicroseconds(DMX_MAB_TIME_US);

	// 4. COnfigura la porta in UART Mode
	palSetLineMode(config_ptr->dmx_config.dmx_tx_line, PAL_MODE_ALTERNATE(config_ptr->dmx_config.af_num));

	// 5. Attiva DE
	palSetLine(config_ptr->dmx_config.dmx_tx_enable_line);

	// 6. Invia il frame
  chMtxLock(&dmx_buffer_mutex);
	uartStartSend(config_ptr->dmx_config.uartDriver, sizeof(dmx_buffer), dmx_buffer);
  chMtxUnlock(&dmx_buffer_mutex);
}

void mudi_dmx_set_channel(uint8_t is16Bit, uint16_t channel_num, uint16_t fine_channel_num, uint16_t channel_value) {
  chMtxLock(&dmx_buffer_mutex);

	if (channel_num >= DMX_CHANNELS)
		return;

	if (is16Bit) {
		if (fine_channel_num >= DMX_CHANNELS)
			return;

		uint8_t msbByte = (uint8_t)(channel_value >> 8);
		uint8_t lsbByte = (uint8_t)(channel_value & 0xFF);

		dmx_buffer[1 + channel_num] = msbByte;
		dmx_buffer[1 + fine_channel_num] = lsbByte;
	}
	else {
		dmx_buffer[1 + channel_num] = (uint8_t)(channel_value & 0xFF);
	}

  chMtxUnlock(&dmx_buffer_mutex);
}

void mudi_dmx_blackout() {
	for (uint16_t i = 0; i <= DMX_CHANNELS; i++) {
		dmx_buffer[i] = 0;
	}
}

uint16_t mudi_dmx_get_channelValue(uint8_t is16Bit, uint16_t channel_num, uint16_t fine_channel_num) {
	if (is16Bit == 1) {
		uint8_t msbByte = dmx_buffer[1 + channel_num];
		uint8_t lsbByte = dmx_buffer[1 + fine_channel_num];

		uint16_t retValue = (msbByte << 8) | lsbByte;
		return retValue;
	}
	else {
		return (uint16_t)dmx_buffer[1 + channel_num];
	}
}

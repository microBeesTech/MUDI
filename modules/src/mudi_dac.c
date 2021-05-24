/*
 * mudi_dac.c
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

dac_config_t dc;

void mudi_dac_write(uint32_t dacPacket);

/** CR1 - BR bits
 * 	000: fPCLK/2
	001: fPCLK/4									SPI_CR1_BR_0
	010: fPCLK/8					SPI_CR1_BR_1
	011: fPCLK/16					SPI_CR1_BR_1 | 	SPI_CR1_BR_0
	100: fPCLK/32	SPI_CR1_BR_2
	101: fPCLK/64	SPI_CR1_BR_2 | 					SPI_CR1_BR_0
	110: fPCLK/128	SPI_CR1_BR_2 | 	SPI_CR1_BR_1
	111: fPCLK/256	SPI_CR1_BR_2 | 	SPI_CR1_BR_1 | 	SPI_CR1_BR_0
 */
void mudi_dac_start() {
	spiStart(dc.spip, dc.conf);
}

void mudi_dac_init(SPIDriver *spip, const SPIConfig* conf) {
	dc.spip = spip;
	dc.conf = conf;

	//DAC configuration registers... leave defaults for now

	//Soft-Reset Delay 200ms
	//mudi_dac_write(0x0005000A);

	//SYNC register, asynchronous mode, the DAC output is set to update immediately
	//mudi_dac_write(0x00020000);

	//CONFIG register, disables the device internal reference,
	//DAC in power-down mode and the DAC output is connected to GND through a 1-kOhm internal resistor
	//mudi_dac_write(0x00030101);

	//GAIN register, RefDiv 1, Gain 1
	//mudi_dac_write(0x00040000);

	//0V output
	//mudi_dac_write(0x0008FF00);531970
	//mudi_dac_set_out_value(0x1E02);
}

void mudi_dac_set_out_value(uint16_t level){
	uint32_t out = 0x080000 + level;
	mudi_dac_write(out);
}

void mudi_dac_write(uint32_t dacPacket) {
	uint8_t txbuf[3];
	txbuf[0] = dacPacket >> 16;
	txbuf[1] = dacPacket >> 8;
	txbuf[2] = dacPacket;

	spiSelect(dc.spip);
	spiSend(dc.spip, 3, &txbuf[0]);
	spiUnselect(dc.spip);
}

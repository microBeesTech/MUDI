/*
 * mudi_dac.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_DAC_H_
#define MUDI_MODULES_INCLUDE_MUDI_DAC_H_

typedef struct {
	SPIDriver *spip;
	const SPIConfig* conf;
} dac_config_t;

void mudi_dac_start(void);
void mudi_dac_init(SPIDriver *spip, const SPIConfig* conf);
void mudi_dac_set_out_value(uint16_t level);

#endif /* MUDI_MODULES_INCLUDE_MUDI_DAC_H_ */

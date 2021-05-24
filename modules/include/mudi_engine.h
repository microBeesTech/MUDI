/*
 * mudi_engine.h
 *
 *  Created on: 15/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_
#define MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_

typedef struct {
	uint8_t status;
	uint8_t data1;
	uint8_t data2;
} midi_message_t;

typedef struct {
	uint8_t sender;
	uint8_t messageCode;
	uint8_t msg_data[MUDI_MAX_SYSEX_DATA_LENGTH];
	uint16_t msg_len;
} mudi_message_t;


void mudi_engine_init(void (*ptr)(mudi_message_t*), mudi_config_t* config);
void mudi_engine_start(void);

void mudi_engine_send_message(mudi_message_t *mm, uint8_t interruptContext);

#endif /* MUDI_MODULES_INCLUDE_MUDI_ENGINE_H_ */

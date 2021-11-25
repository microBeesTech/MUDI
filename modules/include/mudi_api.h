/*
 * mudi_api.h
 *
 *  Created on: 25/apr/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_MUDI_API_H_
#define MUDI_MODULES_INCLUDE_MUDI_API_H_

void mudi_api_init(void (*ptr)(uint8_t*, size_t));
void mudi_api_parse_message(uint8_t* msg, size_t size);

#endif /* MUDI_MODULES_INCLUDE_MUDI_API_H_ */

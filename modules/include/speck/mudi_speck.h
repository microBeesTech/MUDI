/*
 * mudi_cv.h
 *
 *  Created on: 30/nov/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_SPECK_MUDI_SPECK_H_
#define MUDI_MODULES_INCLUDE_SPECK_MUDI_SPECK_H_

#define ROUNDS  27
#define __ror32(a,b) (((a) >> ((b) & 0x1F)) | ((a) << (0x20 - ((b) & 0x1F))))
#define __rol32(a,b) (((a) << ((b) & 0x1F)) | ((a) >> (0x20 - ((b) & 0x1F))))

void mudi_speck_encrypt(uint32_t* out, const uint32_t* in);
void mudi_speck_decrypt(uint32_t* out, const uint32_t* in);
void mudi_speck_init(void);

#endif /* MUDI_MODULES_INCLUDE_SPECK_MUDI_SPECK_H_ */

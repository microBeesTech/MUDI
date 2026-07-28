/*
 * eeprom_i2c_24C256.h
 *
 *  Created on: 09/nov/2021
 *      Author: MarcoLetteri
 */

#ifndef MUDI_MODULES_INCLUDE_STORAGE_MUDI_EEPROM_I2C_24C256_H_
#define MUDI_MODULES_INCLUDE_STORAGE_MUDI_EEPROM_I2C_24C256_H_

#define MUDI_EEPROM_PAGE_SIZE                  64
#define MUDI_EEPROM_SIZE_BYTES                 32768 //256kBit
//#define MUDI_EEPROM_SEQUENCE_SLOT_SIZE         (26 * MUDI_EEPROM_PAGE_SIZE)

void mudi_eeprom_init(void);
void mudi_eeprom_start(void);

uint8_t mudi_eeprom_safe_read(uint16_t readAddress, uint8_t *readBuffer, uint16_t numberOfBytes);
uint8_t mudi_eeprom_safe_write(uint16_t writeAddress, uint8_t *writeBuffer, uint16_t writeBytesLen, uint8_t eraseMode);

//Synchronous (blocking) variants: return 1 on success, 0 on failure.
uint8_t mudi_eeprom_sync_read(uint16_t readAddress, uint8_t *readBuffer, uint16_t numberOfBytes);
uint8_t mudi_eeprom_sync_write(uint16_t writeAddress, uint8_t *writeBuffer, uint16_t writeBytesLen, uint8_t eraseMode);

#endif /* MUDI_MODULES_INCLUDE_STORAGE_MUDI_EEPROM_I2C_24C256_H_ */

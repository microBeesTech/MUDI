/*
 * eeprom_i2c_24C256.c
 *
 *  Created on: 09/nov/2021
 *      Author: MarcoLetteri
 */

#include "mudi.h"

extern mudi_config_t mudi_config;

uint8_t mudi_eeprom_LowLevelRead(uint16_t readAddress, uint8_t *readBuffer, uint16_t readBytesLen) {
	msg_t status = MSG_OK;
	sysinterval_t tmo = TIME_MS2I(10);

	uint8_t readCmdBuffer[2];

	uint16_t readCounter = 0;
	uint16_t toRead = MUDI_EEPROM_PAGE_SIZE;
	uint8_t batchSize = MUDI_EEPROM_PAGE_SIZE;

	uint16_t delta_page = readAddress % 64;

	if ((delta_page + readBytesLen) > MUDI_EEPROM_PAGE_SIZE) {
		batchSize = MUDI_EEPROM_PAGE_SIZE - delta_page;
	} else {
		batchSize = delta_page + readBytesLen;
	}

	do {
		if (readBytesLen > batchSize) {
			toRead = batchSize;
		} else {
			toRead = readBytesLen;
		}

		readCmdBuffer[0] = (readAddress + readCounter) >> 8;    //HIGH BYTE
		readCmdBuffer[1] = (readAddress + readCounter);         //LOW BYTE

		uint8_t retryCount = 10;

		if ((readAddress + readCounter + toRead) <= MUDI_EEPROM_SIZE_BYTES) {
			do {
				status = i2cMasterTransmitTimeout(mudi_config.storage_config.storage_i2cDriver, mudi_config.storage_config.i2cAddress, &readCmdBuffer[0], 2, readBuffer + readCounter, toRead, tmo);
				if (status != MSG_OK) {
					chThdSleepMilliseconds(5);
				}
				retryCount--;
			} while ((status != MSG_OK ) && (retryCount > 0));
		}

		if (retryCount == 0) {
			return MSG_TIMEOUT ;
		}
		readBytesLen -= toRead;
		readCounter += toRead;

		//After first batch we are sure the starting address is a multiple of PAGE SIZE...
		batchSize = MUDI_EEPROM_PAGE_SIZE;
	} while (readBytesLen > 0);

	return (status == MSG_OK );
}

uint8_t mudi_eeprom_LowLevelWrite(uint16_t writeAddress, uint8_t *writeBuffer, uint16_t writeBytesLen, uint8_t eraseMode) {
	msg_t status = MSG_OK;
	sysinterval_t tmo = TIME_MS2I(10);

	uint8_t writeCmdBuffer[2 + MUDI_EEPROM_PAGE_SIZE];
	uint16_t writeCounter = 0;
	uint8_t toWrite = MUDI_EEPROM_PAGE_SIZE;
	uint8_t batchSize = MUDI_EEPROM_PAGE_SIZE;

	uint16_t delta_page = writeAddress % 64;

	if ((delta_page + writeBytesLen) > MUDI_EEPROM_PAGE_SIZE) {
		batchSize = MUDI_EEPROM_PAGE_SIZE - delta_page;
	} else {
		batchSize = delta_page + writeBytesLen;
	}

	do {
		if (writeBytesLen > batchSize) {
			toWrite = batchSize;
		} else {
			toWrite = writeBytesLen;
		}

		writeCmdBuffer[0] = (writeAddress + writeCounter) >> 8;    //HIGH BYTE
		writeCmdBuffer[1] = (writeAddress + writeCounter);         //LOW BYTE

		for (uint8_t y = 0; y < toWrite; y++) {
			if (eraseMode) {
				writeCmdBuffer[2 + y] = 0xFF;
			} else {
				writeCmdBuffer[2 + y] = *(writeBuffer + y + writeCounter);
			}
		}

		uint8_t retryCount = 10;

		if ((writeAddress + writeCounter + toWrite) <= MUDI_EEPROM_SIZE_BYTES) {
			do {
				status = i2cMasterTransmitTimeout(mudi_config.storage_config.storage_i2cDriver, mudi_config.storage_config.i2cAddress, &writeCmdBuffer[0], toWrite + 2, NULL, 0, tmo);
				retryCount--;
			} while ((status != MSG_OK ) && (retryCount > 0));
		}

		if (retryCount == 0) {
			return MSG_TIMEOUT ;
		}

		writeBytesLen -= toWrite;
		writeCounter += toWrite;

		chThdSleepMilliseconds(10);

		//After first batch we are sure the starting address is a multiple of PAGE SIZE...
		batchSize = MUDI_EEPROM_PAGE_SIZE;
	} while (writeBytesLen > 0);

	return (status == MSG_OK );
}


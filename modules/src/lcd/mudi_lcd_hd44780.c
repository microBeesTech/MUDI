/*
 * leds.c
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#include "mudi.h"

extern mudi_config_t mudi_config;

/* LCD REGISTERS */
#define LCD_INSTRUCTION_R               PAL_LOW
#define LCD_DATA_R                      PAL_HIGH

/* LCD_INSTRUCTIONS */
#define LCD_CLEAR_DISPLAY               0x01

#define LCD_RETURN_HOME                 0x02

#define LCD_EMS                         0x04
#define LCD_EMS_S                       0x01
#define LCD_EMS_ID                      0x02

#define LCD_DC                          0x08
#define LCD_DC_B                        0x01
#define LCD_DC_C                        0x02
#define LCD_DC_D                        0x04

#define LCD_CDS                         0x10
#define LCD_CDS_RL                      0x04
#define LCD_CDS_SC                      0x08

#define LCD_FS                          0x20
#define LCD_FS_F                        0x04
#define LCD_FS_N                        0x08
#define LCD_FS_DL                       0x10

#define LCD_SET_CGRAM_ADDRESS           0x40
#define LCD_SET_CGRAM_ADDRESS_MASK      0X3F

#define LCD_SET_DDRAM_ADDRESS           0x80
#define LCD_SET_DDRAM_ADDRESS_MASK      0X7F

#define LCD_BUSY_FLAG                   0X80

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

/**
 * @brief   LCDD1 driver identifier.
 */
LCDDriver LCDD1;

/*===========================================================================*/
/* Driver local types.                                                       */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local variables.                                                   */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

/**
 * @brief   Get the busy flag
 *
 * @param[in] lcdp          LCD driver
 *
 * @return                  The LCD status.
 * @retval TRUE             if the LCD is busy on internal operation.
 * @retval FALSE            if the LCD is in idle.
 *
 * @notapi
 */
static bool hd44780IsBusy(LCDDriver *lcdp) {
	bool busy;
	unsigned ii;

	/* Configuring Data PINs as Input. */
	for (ii = 0; ii < LINE_DATA_LEN; ii++)
		palSetLineMode(lcdp->config->pinmap->D[ii], PAL_MODE_INPUT);

	//palSetLine(lcdp->config->pinmap->RW);
	palClearLine(lcdp->config->pinmap->RS);

	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	busy = (palReadLine(lcdp->config->pinmap->D[LINE_DATA_LEN - 1]) == PAL_HIGH);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);

#if LCD_USE_4_BIT_MODE
	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
#endif
	//return busy;
	return false;
}

/**
 * @brief   Write a data into a register for the lcd
 *
 * @param[in] lcdp          LCD driver
 * @param[in] reg           Register id
 * @param[in] value         Writing value
 *
 * @notapi
 */
static void hd44780WriteRegister(LCDDriver *lcdp, uint8_t reg, uint8_t value) {

	unsigned ii;

	while (hd44780IsBusy(lcdp))
		;

	/* Configuring Data PINs as Output Push Pull. */
	for (ii = 0; ii < LINE_DATA_LEN; ii++)
		palSetLineMode(lcdp->config->pinmap->D[ii], PAL_MODE_OUTPUT_PUSHPULL | PAL_STM32_OSPEED_HIGHEST);

	//palClearLine(lcdp->config->pinmap->RW);//... always in write mode
	palWriteLine(lcdp->config->pinmap->RS, reg);

#if LCD_USE_4_BIT_MODE
	for (ii = 0; ii < LINE_DATA_LEN; ii++) {
		if (value & (1 << (ii + 4)))
			palSetLine(lcdp->config->pinmap->D[ii]);
		else
			palClearLine(lcdp->config->pinmap->D[ii]);
	}
	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);

	for (ii = 0; ii < LINE_DATA_LEN; ii++) {
		if (value & (1 << ii))
			palSetLine(lcdp->config->pinmap->D[ii]);
		else
			palClearLine(lcdp->config->pinmap->D[ii]);
	}
	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
#else
	for(ii = 0; ii < LINE_DATA_LEN; ii++) {
		if(value & (1 << ii))
		palSetLine(lcdp->config->pinmap->D[ii]);
		else
		palClearLine(lcdp->config->pinmap->D[ii]);
	}
	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
#endif
}

/**
 * @brief   Perform a initialization by instruction as explained in HD44780
 *          datasheet.
 * @note    This reset is required after a mis-configuration or if there aren't
 *          condition to enable internal reset circuit.
 *
 * @param[in] lcdp          LCD driver
 *
 * @notapi
 */
static void hd44780InitByIstructions(LCDDriver *lcdp) {
	unsigned ii;

	osalThreadSleepMilliseconds(50);
	for (ii = 0; ii < LINE_DATA_LEN; ii++) {
		palSetLineMode(lcdp->config->pinmap->D[ii], PAL_MODE_OUTPUT_PUSHPULL | PAL_STM32_OSPEED_HIGHEST);
		palClearLine(lcdp->config->pinmap->D[ii]);
	}

	palClearLine(lcdp->config->pinmap->E);
	//palClearLine(lcdp->config->pinmap->RW);
	palClearLine(lcdp->config->pinmap->RS);

	palSetLine(lcdp->config->pinmap->D[LINE_DATA_LEN - 3]);
	palSetLine(lcdp->config->pinmap->D[LINE_DATA_LEN - 4]);

	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(5);


	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);

	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);

#if LCD_USE_4_BIT_MODE
	palSetLine(lcdp->config->pinmap->D[LINE_DATA_LEN - 3]);
	palClearLine(lcdp->config->pinmap->D[LINE_DATA_LEN - 4]);
	palSetLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
	palClearLine(lcdp->config->pinmap->E);
	osalThreadSleepMilliseconds(1);
#endif


	/* Configuring data interface */
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_FS | LCD_DATA_LENGHT | lcdp->config->font | lcdp->config->lines);

	/* Setting display control turning on display */
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_DC | LCD_DC_D | lcdp->config->cursor | lcdp->config->blinking);

	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_CLEAR_DISPLAY);

	/* Setting Entry Mode */
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_EMS | LCD_EMS_ID);
}

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   LCD Complex Driver initialization.
 *
 * @init
 */
void mudi_lcd_hd44780_lcdInit(void) {

	/* Object initialization */
	mudi_lcd_hd44780_lcdObjectInit(&LCDD1);
}

/**
 * @brief   Initializes an instance.
 *
 * @param[out] lcdp         pointer to the @p LCDDriver object
 *
 * @init
 */
void mudi_lcd_hd44780_lcdObjectInit(LCDDriver *lcdp) {

	lcdp->state = LCD_STOP;
	lcdp->config = NULL;
	lcdp->backlight = 0;
}

/**
 * @brief   Configures and activates the LCD Complex Driver  peripheral.
 *
 * @param[in] lcd   pointer to the @p LCDDriver object
 * @param[in] config    pointer to the @p LCDConfig object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdStart(LCDDriver *lcdp, const LCDConfig *config) {

	osalDbgCheck((lcdp != NULL) && (config != NULL));

	osalDbgAssert((lcdp->state == LCD_STOP) || (lcdp->state == LCD_ACTIVE), "lcdStart(), invalid state");

	lcdp->config = config;
	lcdp->contrast = lcdp->config->default_contrast;
	lcdp->backlight = lcdp->config->default_backlight;

	/* Initializing HD44780 by instructions. */
	hd44780InitByIstructions(lcdp);

#if LCD_USE_DIMMABLE_BACKLIGHT
	pwmEnableChannel(lcdp->config->backlight_pwmp, lcdp->config->backlight_channelid, PWM_PERCENTAGE_TO_WIDTH(lcdp->config->backlight_pwmp, 6200));
#else
	palWriteLine(lcdp->config->pinmap->A, lcdp->config->backlight ? PAL_HIGH : PAL_LOW);
#endif

#if LCD_USE_DIMMABLE_CONTRAST
	pwmEnableChannel(lcdp->config->contrast_pwmp, lcdp->config->contrast_channelid, PWM_PERCENTAGE_TO_WIDTH(lcdp->config->contrast_pwmp, 9700));
#endif

	lcdp->state = LCD_ACTIVE;
}

/**
 * @brief   Deactivates the LCD Complex Driver  peripheral.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdStop(LCDDriver *lcdp) {

	osalDbgCheck(lcdp != NULL);

	osalDbgAssert((lcdp->state == LCD_STOP) || (lcdp->state == LCD_ACTIVE), "lcdStop(), invalid state");
#if LCD_USE_DIMMABLE_BACKLIGHT
	pwmStop(lcdp->config->backlight_pwmp);
#else
	palClearLine(lcdp->config->pinmap->A);
#endif
#if LCD_USE_DIMMABLE_CONTRAST
	pwmStop(lcdp->config->contrast_pwmp);
#endif
	lcdp->backlight = 0;
	lcdp->contrast = 0;
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_DC);
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_CLEAR_DISPLAY);
	lcdp->state = LCD_STOP;
}

/**
 * @brief   Turn on back-light.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdBacklightOn(LCDDriver *lcdp) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdBacklightOn(), invalid state");
#if LCD_USE_DIMMABLE_CONTRAST
	pwmEnableChannel(lcdp->config->backlight_pwmp, lcdp->config->backlight_channelid, PWM_PERCENTAGE_TO_WIDTH(lcdp->config->backlight_pwmp, 10000));

#else
	palSetLine(lcdp->config->pinmap->A);
#endif
	lcdp->backlight = 100;
}

/**
 * @brief   Turn off back-light.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdBacklightOff(LCDDriver *lcdp) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdBacklightOff(), invalid state");
#if LCD_USE_DIMMABLE_CONTRAST
	pwmDisableChannel(lcdp->config->backlight_pwmp, lcdp->config->backlight_channelid);

#else
	palClearLine(lcdp->config->pinmap->A);
#endif
	lcdp->backlight = 0;
}

/**
 * @brief   Clears display and return cursor in the first position.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdClearDisplay(LCDDriver *lcdp) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdClearDisplay(), invalid state");
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_CLEAR_DISPLAY);
}

/**
 * @brief   Return cursor in the first position.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdReturnHome(LCDDriver *lcdp) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdReturnHome(), invalid state");
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_RETURN_HOME);
}

/**
 * @brief   Set DDRAM address position leaving data unchanged.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 * @param[in] add       DDRAM address (from 0 to LCD_DDRAM_MAX_ADDRESS)
 *
 * @api
 */
void lcdSetAddress(LCDDriver *lcdp, uint8_t add) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdSetAddress(), invalid state");
	if (add > LCD_SET_DDRAM_ADDRESS_MASK)
		return;
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_SET_DDRAM_ADDRESS | add);
}

/**
 * @brief   Writes string starting from a certain position.
 *
 * @detail  If string lenght exceeds, then is cutted
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 * @param[in] string    string to write
 * @param[in] pos       position for cursor (from 0 to LCD_DDRAM_MAX_ADDRESS)
 *
 * @api
 */
void mudi_lcd_hd44780_lcdWriteString(LCDDriver *lcdp, char* string, uint8_t pos) {
	int32_t iteration;

	osalDbgCheck((lcdp != NULL) && (string != NULL));
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdWriteString(), invalid state");

	iteration = LCD_SET_DDRAM_ADDRESS_MASK - pos + 1;

	if (iteration > 0) {
		lcdSetAddress(lcdp, pos);
		while ((*string != '\0') && (iteration > 0)) {
			hd44780WriteRegister(lcdp, LCD_DATA_R, *string);
			string++;
			iteration--;
		}
	} else
		return;
}

/**
 * @brief   Makes a shift according to an arbitrary direction
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 * @param[in] dir       direction (LCD_RIGHT or LCD_LEFT)
 *
 * @api
 */
void mudi_lcd_hd44780_lcdDoDisplayShift(LCDDriver *lcdp, uint8_t dir) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdDoDisplayShift(), invalid state");
	hd44780WriteRegister(lcdp, LCD_INSTRUCTION_R, LCD_CDS | LCD_CDS_SC | dir);
}

#if LCD_USE_DIMMABLE_CONTRAST
/**
 * @brief   Set contrast percentage.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 * @param[in] perc      contrast percentage (from 0 to 100)
 *
 * @api
 */
void mudi_lcd_hd44780_lcdSetContrast(LCDDriver *lcdp, uint32_t perc) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdSetContrast(), invalid state");
	pwmEnableChannel(lcdp->config->contrast_pwmp, lcdp->config->contrast_channelid, PWM_PERCENTAGE_TO_WIDTH(lcdp->config->contrast_pwmp, perc * 100));
	lcdp->contrast = perc;
}
#endif

#if LCD_USE_DIMMABLE_BACKLIGHT
/**
 * @brief   Set back-light percentage.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 * @param[in] perc      back-light percentage (from 0 to 100)
 *
 * @api
 */
void mudi_lcd_hd44780_lcdSetBacklight(LCDDriver *lcdp, uint32_t perc) {

	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdSetBacklight(), invalid state");
	pwmEnableChannel(lcdp->config->backlight_pwmp, lcdp->config->backlight_channelid, PWM_PERCENTAGE_TO_WIDTH(lcdp->config->backlight_pwmp, perc * 100));
	lcdp->backlight = perc;
}

/**
 * @brief   Shift back-light from current value to 0.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdBacklightFadeOut(LCDDriver *lcdp) {
	uint32_t curr = lcdp->backlight;
	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdBacklightFadeOut(), invalid state");
	while (curr != 0) {
		curr--;
		lcdSetBacklight(lcdp, curr);
		osalThreadSleepMilliseconds(10);
	}
}

/**
 * @brief   Shift back-light from current value to 100.
 *
 * @param[in] lcdp      pointer to the @p LCDDriver object
 *
 * @api
 */
void mudi_lcd_hd44780_lcdBacklightFadeIn(LCDDriver *lcdp) {
	uint32_t curr = lcdp->backlight;
	osalDbgCheck(lcdp != NULL);
	osalDbgAssert((lcdp->state == LCD_ACTIVE), "lcdBacklightFadeIn(), invalid state");
	while (curr != 100) {
		curr++;
		lcdSetBacklight(lcdp, curr);
		osalThreadSleepMilliseconds(10);
	}
}
#endif

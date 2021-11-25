/*
 * leds.h
 *
 *  Created on: 25/lug/2019
 *      Author: Administrator
 */

#ifndef MODULES_LCD_HD44780_H_
#define MODULES_LCD_HD44780_H_

#define   LCD_RIGHT                     0x04
#define   LCD_LEFT                      0x00

#if !defined(LCD_USE_DIMMABLE_CONTRAST) || defined(__DOXYGEN__)
#define LCD_USE_DIMMABLE_CONTRAST               TRUE
#endif

#if !defined(LCD_USE_DIMMABLE_BACKLIGHT) || defined(__DOXYGEN__)
#define LCD_USE_DIMMABLE_BACKLIGHT              TRUE
#endif

#define LCD_USE_4_BIT_MODE              TRUE

#if LCD_USE_4_BIT_MODE
#define LINE_DATA_LEN                   4
#define LCD_DATA_LENGHT                 0x00
#else
#define LINE_DATA_LEN                   8
#define LCD_DATA_LENGHT                 0x10
#endif

#if LCD_USE_DIMMABLE_CONTRAST && !HAL_USE_PWM
#error "LCD_USE_DIMMABLE_CONTRAST requires HAL_USE_PWM"
#endif

#if LCD_USE_DIMMABLE_BACKLIGHT && !HAL_USE_PWM
#error "LCD_USE_DIMMABLE_BACKLIGHT requires HAL_USE_PWM"
#endif

typedef struct {
	/**
	 * @brief  Register selector PIN
	 */
	ioline_t RS;
	/**
	 * @brief  Enable PIN
	 */
	ioline_t E;
	/**
	 * @brief  Back-light anode pin
	 */
	ioline_t A;
	/**
	 * @brief  Data PINs
	 */
	ioline_t D[LINE_DATA_LEN];
} lcd_pins_t;

/**
 * @brief  LCD cursor control
 */
typedef enum {
	LCD_CURSOR_OFF = 0x00, LCD_CURSOR_ON = 0x02,
} lcd_cursor_t;

/**
 * @brief  LCD blinking control
 */
typedef enum {
	LCD_BLINKING_OFF = 0x00, LCD_BLINKING_ON = 0x01,
} lcd_blinking_t;

/**
 * @brief  LCD display settings
 */
typedef enum {
	LCD_SET_FONT_5X8 = 0x00, LCD_SET_FONT_5X10 = 0x04
} lcd_set_font_t;

/**
 * @brief  LCD display settings
 */
typedef enum {
	LCD_SET_1LINE = 0x00, LCD_SET_2LINES = 0x08
} lcd_set_lines_t;
/** @}  */

/**
 * @brief   Driver state machine possible states.
 */
typedef enum {
	LCD_UNINIT = 0, LCD_STOP = 1, LCD_ACTIVE = 2,
} lcd_state_t;

/**
 * @brief   LCD configuration structure.
 */
typedef struct {
	/**
	 * @brief  LCD cursor control
	 */
	lcd_cursor_t cursor;
	/**
	 * @brief  LCD blinking control
	 */
	lcd_blinking_t blinking;
	/**
	 * @brief  LCD font settings
	 */
	lcd_set_font_t font;
	/**
	 * @brief  LCD lines settings
	 */
	lcd_set_lines_t lines;
	/**
	 * @brief  LCD PIN-map
	 */
	lcd_pins_t const *pinmap;
	/**
	 * @brief  Initial Back-light percentage (from 0 to 100)
	 * @note   If !LCD_USE_DIMMABLE_BACKLIGHT this is just true or false
	 */
#if LCD_USE_DIMMABLE_CONTRAST
	/**
	 * @brief  PWM driver for back-light managing
	 */
	PWMDriver *contrast_pwmp;
	/**
	 * @brief  PWM driver configuration
	 */
	PWMConfig const *contrast_pwmcfgp;
	/**
	 * @brief  PWM channel id
	 */
	uint32_t contrast_channelid;
	uint32_t default_contrast;
#endif
#if LCD_USE_DIMMABLE_BACKLIGHT
	/**
	 * @brief  PWM driver for back-light managing
	 */
	PWMDriver *backlight_pwmp;
	/**
	 * @brief  PWM driver configuration
	 */
	PWMConfig const *backlight_pwmcfgp;
	/**
	 * @brief  PWM channel id
	 */
	uint32_t backlight_channelid;
	uint32_t default_backlight;
#endif
} LCDConfig;

/**
 * @brief   Structure representing an LCD driver.
 */
typedef struct {
	/**
	 * @brief Driver state.
	 */
	lcd_state_t state;
	/**
	 * @brief  Current Contrast percentage (from 0 to 100)
	 *
	 * @detail When LCD_USE_DIMMABLE_CONTRAST is false, this is considered like boolean
	 */
	uint32_t contrast;
	/**
	 * @brief  Current BackLight percentage (from 0 to 100)
	 *
	 * @detail When LCD_USE_DIMMABLE_BACKLIGHT is false, this is considered like boolean
	 */
	uint32_t backlight;
	/**
	 * @brief Current configuration data.
	 */
	const LCDConfig *config;
} LCDDriver;

extern LCDDriver LCDD1;

void mudi_lcd_hd44780_lcdInit(void);
void mudi_lcd_hd44780_lcdObjectInit(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdStart(LCDDriver *lcdp, const LCDConfig *config);
void mudi_lcd_hd44780_lcdStop(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdBacklightOn(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdBacklightOff(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdClearDisplay(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdReturnHome(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdSetAddress(LCDDriver *lcdp, uint8_t add);
void mudi_lcd_hd44780_lcdWriteString(LCDDriver *lcdp, char* string, uint8_t pos);
void mudi_lcd_hd44780_lcdDoDisplayShift(LCDDriver *lcdp, uint8_t dir);
#if LCD_USE_DIMMABLE_CONTRAST
void mudi_lcd_hd44780_lcdSetContrast(LCDDriver *lcdp, uint32_t perc);
#endif /* LCD_USE_DIMMABLE_CONTRAST */
#if LCD_USE_DIMMABLE_BACKLIGHT
void mudi_lcd_hd44780_lcdSetBacklight(LCDDriver *lcdp, uint32_t perc);
void mudi_lcd_hd44780_lcdBacklightFadeOut(LCDDriver *lcdp);
void mudi_lcd_hd44780_lcdBacklightFadeIn(LCDDriver *lcdp);
#endif
#endif /* MODULES_LCD_HD44780_H_ */

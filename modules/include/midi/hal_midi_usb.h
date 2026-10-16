/*
    ChibiOS - Copyright (C) 2006..2018 Giovanni Di Sirio

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

/**
 * @file    hal_midi_usb.h
 * @brief   Midi over USB Driver macros and structures.
 *
 * @addtogroup MIDI_USB
 * @{
 */

#ifndef HAL_MIDI_USB_H
#define HAL_MIDI_USB_H

#include "mudi.h"

#if (HAL_USE_MIDI_USB == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @name    MIDI_USB configuration options
 * @{
 */
/**
 * @brief   Midi over USB buffers size.
 * @details Configuration parameter, the buffer size must be a multiple of
 *          the USB data endpoint maximum packet size.
 * @note    The default is 64 bytes for both the transmission and receive
 *          buffers.
 */
#if !defined(MIDI_USB_BUFFERS_SIZE) || defined(__DOXYGEN__)
#define MIDI_USB_BUFFERS_SIZE     64
#endif

/**
 * @brief   Midi over USB number of buffers.
 * @note    Was 2; raised to 4 to give the non-blocking TX path headroom so that
 *          UI/SysEx traffic (e.g. per-step ControlTribe playhead updates) can
 *          still get through under load while realtime musical traffic keeps its
 *          reserved buffer. See MUDI_MIDI_USB_TX_RESERVE_BUFFERS in mudi_usb.c
 *          and plan glowing-sphinx. Cost: ~+270 B RAM (ib+ob), all MUDI products.
 */
#if !defined(MIDI_USB_BUFFERS_NUMBER) || defined(__DOXYGEN__)
#define MIDI_USB_BUFFERS_NUMBER   4
#endif

/**
 * @brief   Vendor ID Usb Midi Descriptor
 */
#ifndef HAL_MIDI_USB_VENDOR_ID
#define HAL_MIDI_USB_VENDOR_ID  0x1394
#endif

/**
 * @brief   Product ID Usb Midi Descriptor
 */
#ifndef HAL_MIDI_USB_PRODUCT_ID
#define HAL_MIDI_USB_PRODUCT_ID 0x1277
#endif

/**
 * @brief   Version ID Usb Midi Descriptor
 */
#ifndef HAL_MIDI_USB_VERSION_ID
#define HAL_MIDI_USB_VERSION_ID	0x0200
#endif

/**
 * @brief   USB Driver
 */
#ifndef 	HAL_MIDI_USB_DRIVER
#define  	HAL_MIDI_USB_DRIVER	USBD2
#endif


#if !defined(HAL_MIDI_USB_MAX_PACKET_SIZE) || defined(__DOXYGEN__)
#define HAL_MIDI_USB_MAX_PACKET_SIZE     64
#endif
#if !defined(HAL_MIDI_USB_EP_DATA_IN_SIZE) || defined(__DOXYGEN__)
#define HAL_MIDI_USB_EP_DATA_IN_SIZE     64
#endif
#if !defined(HAL_MIDI_USB_EP_DATA_OUT_SIZE) || defined(__DOXYGEN__)
#define HAL_MIDI_USB_EP_DATA_OUT_SIZE     64
#endif


#define HAL_MIDI_SUB_SELFPOWERED 0xC0
#define HAL_MIDI_SUB_BUSPOWERED  0x80

#if !defined(HAL_MIDI_BMATTRIBUTES) || defined(__DOXYGEN__)
#define HAL_MIDI_BMATTRIBUTES	HAL_MIDI_SUB_BUSPOWERED
#endif

#define HAL_MIDI_USB_SYSEX_MAX_LEN   293  // 256 * 8 / 7 // (256 data)


/** @} */

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if HAL_USE_USB == FALSE
#error "Midi over USB Driver requires HAL_USE_USB"
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief Driver state machine possible states.
 */
typedef enum {
  MDU_UNINIT = 0,                   /**< Not initialized.                   */
  MDU_STOP = 1,                     /**< Stopped.                           */
  MDU_READY = 2                     /**< Ready.                             */
} mdustate_t;

/**
 * @brief   Structure representing a midi over USB driver.
 */
typedef struct MidiUSBDriver MidiUSBDriver;

/**
 * @brief   Midi over USB Driver configuration structure.
 * @details An instance of this structure must be passed to @p mduStart()
 *          in order to configure and start the driver operations.
 */
typedef struct {
  /**
   * @brief   USB driver to use.
   */
  USBDriver                 *usbp;
  /**
   * @brief   Bulk IN endpoint used for outgoing data transfer.
   */
  usbep_t                   bulk_in;
  /**
   * @brief   Bulk OUT endpoint used for incoming data transfer.
   */
  usbep_t                   bulk_out;

} MidiUSBConfig;

/**
 * @brief   @p MidiDriver specific data.
 */
#define _midi_usb_driver_data                                             \
  _base_asynchronous_channel_data                                           \
  /* Driver state.*/                                                        \
  mdustate_t                state;                                          \
  /* Input buffers queue.*/                                                 \
  input_buffers_queue_t     ibqueue;                                        \
  /* Output queue.*/                                                        \
  output_buffers_queue_t    obqueue;                                        \
  /* Input buffer.*/                                                        \
  uint8_t                   ib[BQ_BUFFER_SIZE(MIDI_USB_BUFFERS_NUMBER,    \
                                              MIDI_USB_BUFFERS_SIZE)];    \
  /* Output buffer.*/                                                       \
  uint8_t                   ob[BQ_BUFFER_SIZE(MIDI_USB_BUFFERS_NUMBER,    \
                                              MIDI_USB_BUFFERS_SIZE)];    \
  /* End of the mandatory fields.*/                                         \
  uint8_t deviceID;															\
  /* Current configuration data.*/                                          \
  const MidiUSBConfig     *config;

/**
 * @brief   @p MidiUSBDriver specific methods.
 */
#define _midi_usb_driver_methods                                          \
  _base_asynchronous_channel_methods

/**
 * @extends BaseAsynchronousChannelVMT
 *
 * @brief   @p MidiDriver virtual methods table.
 */
struct MidiUSBDriverVMT {
  _midi_usb_driver_methods
};

/**
 * @extends BaseAsynchronousChannel
 *
 * @brief   Full duplex midi driver class.
 * @details This class extends @p BaseAsynchronousChannel by adding physical
 *          I/O queues.
 */
struct MidiUSBDriver {
  /** @brief Virtual Methods Table.*/
  const struct MidiUSBDriverVMT *vmt;
  _midi_usb_driver_data
};

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#ifdef __cplusplus
extern "C" {
#endif
  void mduInit(void);
  void mduObjectInit(MidiUSBDriver *mdup);
  void mduStart(MidiUSBDriver *mdup, const MidiUSBConfig *config);
  void mduStop(MidiUSBDriver *mdup);
  void mduSuspendHookI(MidiUSBDriver *mdup);
  void mduWakeupHookI(MidiUSBDriver *mdup);
  void mduConfigureHookI(MidiUSBDriver *mdup);
  bool mduRequestsHook(USBDriver *usbp);
  void mduSOFHookI(MidiUSBDriver *mdup);
  void mduDataTransmitted(USBDriver *usbp, usbep_t ep);
  void mduDataReceived(USBDriver *usbp, usbep_t ep);


#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_MIDI_USB == TRUE */

#endif /* HAL_MIDI_USB_H */

/** @} */

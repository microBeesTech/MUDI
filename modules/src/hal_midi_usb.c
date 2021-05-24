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
 * @file    hal_midi_usb.c
 * @brief   Midi over USB Driver code.
 *
 * @addtogroup MIDI_USB
 * @{
 */

#include "mudi.h"

#if (HAL_USE_MIDI_USB == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/



/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

static bool mdu_start_receive(MidiUSBDriver *mdup) {
  uint8_t *buf;

  /* If the USB driver is not in the appropriate state then transactions
     must not be started.*/
  if ((usbGetDriverStateI(mdup->config->usbp) != USB_ACTIVE) ||
      (mdup->state != MDU_READY)) {
    return true;
  }

  /* Checking if there is already a transaction ongoing on the endpoint.*/
  if (usbGetReceiveStatusI(mdup->config->usbp, mdup->config->bulk_in)) {
    return true;
  }

  /* Checking if there is a buffer ready for incoming data.*/
  buf = ibqGetEmptyBufferI(&mdup->ibqueue);
  if (buf == NULL) {
    return true;
  }

  /* Buffer found, starting a new transaction.*/
  usbStartReceiveI(mdup->config->usbp, mdup->config->bulk_out,
                   buf, MIDI_USB_BUFFERS_SIZE);

  return false;
}

/*
 * Interface implementation.
 */


static size_t _write(void *ip, const uint8_t *bp, size_t n) {
  size_t ret;

    if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
      return 0;
    }

    ret = obqWriteTimeout(&((MidiUSBDriver *)ip)->obqueue, bp,
                           n, TIME_INFINITE);
    if (!ret) {
  	  return 0;
    }

    obqFlush(&((MidiUSBDriver *)ip)->obqueue);

    return ret;
}

static size_t _read(void *ip, uint8_t *bp, size_t n) {

	if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
		  return 0;
		}

  return ibqReadTimeout(&((MidiUSBDriver *)ip)->ibqueue, bp,
                        n, TIME_INFINITE);
}

static msg_t _put(void *ip, uint8_t b) {

	 if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
	    return MSG_RESET;
	  }

  return obqPutTimeout(&((MidiUSBDriver *)ip)->obqueue, b, TIME_INFINITE);
}

static msg_t _get(void *ip) {

	if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
	    return MSG_RESET;
	  }

  return ibqGetTimeout(&((MidiUSBDriver *)ip)->ibqueue, TIME_INFINITE);
}

static msg_t _putt(void *ip, uint8_t b, sysinterval_t timeout) {

	if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
	    return MSG_RESET;
	  }

  return obqPutTimeout(&((MidiUSBDriver *)ip)->obqueue, b, timeout);
}

static msg_t _gett(void *ip, sysinterval_t timeout) {

	if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
	    return MSG_RESET;
	  }


  return ibqGetTimeout(&((MidiUSBDriver *)ip)->ibqueue, timeout);
}

static size_t _writet(void *ip, const uint8_t *bp, size_t n,
                      sysinterval_t timeout) {

	if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
	    return 0;
	  }

  return obqWriteTimeout(&((MidiUSBDriver *)ip)->obqueue, bp, n, timeout);
}

static size_t _readt(void *ip, uint8_t *bp, size_t n,
                     sysinterval_t timeout) {

	if (usbGetDriverStateI(((MidiUSBDriver *)ip)->config->usbp) != USB_ACTIVE) {
		    return 0;
		  }

  return ibqReadTimeout(&((MidiUSBDriver *)ip)->ibqueue, bp, n, timeout);
}



static const struct MidiUSBDriverVMT vmt = {
  (size_t)0,
  _write, _read, _put, _get,
  _putt, _gett, _writet, _readt,
  0
};

/**
 * @brief   Notification of empty buffer released into the input buffers queue.
 *
 * @param[in] bqp       the buffers queue pointer.
 */
static void ibnotify(io_buffers_queue_t *bqp) {
  MidiUSBDriver *mdup = bqGetLinkX(bqp);
  (void) mdu_start_receive(mdup);
}

/**
 * @brief   Notification of filled buffer inserted into the output buffers queue.
 *
 * @param[in] bqp       the buffers queue pointer.
 */
static void obnotify(io_buffers_queue_t *bqp) {
  size_t n;
  MidiUSBDriver *mdup = bqGetLinkX(bqp);

  /* If the USB driver is not in the appropriate state then transactions
     must not be started.*/
  if ((usbGetDriverStateI(mdup->config->usbp) != USB_ACTIVE) ||
      (mdup->state != MDU_READY)) {
    return;
  }

  /* Checking if there is already a transaction ongoing on the endpoint.*/
  if (!usbGetTransmitStatusI(mdup->config->usbp, mdup->config->bulk_in)) {
    /* Getting a full buffer, a buffer is available for sure because this
       callback is invoked when one has been inserted.*/
    uint8_t *buf = obqGetFullBufferI(&mdup->obqueue, &n);
    osalDbgAssert(buf != NULL, "buffer not found");
    usbStartTransmitI(mdup->config->usbp, mdup->config->bulk_in, buf, n);
  }
}

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Midi Driver initialization.
 * @note    This function is implicitly invoked by @p halInit(), there is
 *          no need to explicitly initialize the driver.
 *
 * @init
 */
void mduInit(void) {
}

/**
 * @brief   Initializes a generic full duplex driver object.
 * @details The HW dependent part of the initialization has to be performed
 *          outside, usually in the hardware initialization code.
 *
 * @param[out] mdup     pointer to a @p MidiUSBDriver structure
 *
 * @init
 */
void mduObjectInit(MidiUSBDriver *mdup) {

  mdup->vmt = &vmt;
  osalEventObjectInit(&mdup->event);
  mdup->state = MDU_STOP;
  ibqObjectInit(&mdup->ibqueue, true, mdup->ib,
                MIDI_USB_BUFFERS_SIZE, MIDI_USB_BUFFERS_NUMBER,
                ibnotify, mdup);
  obqObjectInit(&mdup->obqueue, true, mdup->ob,
                MIDI_USB_BUFFERS_SIZE, MIDI_USB_BUFFERS_NUMBER,
                obnotify, mdup);
}

/**
 * @brief   Configures and starts the driver.
 *
 * @param[in] mdup      pointer to a @p MidiUSBDriver object
 * @param[in] config    the midi over USB driver configuration
 *
 * @api
 */
void mduStart(MidiUSBDriver *mdup, const MidiUSBConfig *config) {
  USBDriver *usbp = config->usbp;

  osalDbgCheck(mdup != NULL);

  osalSysLock();
  osalDbgAssert((mdup->state == MDU_STOP) || (mdup->state == MDU_READY),
                "invalid state");
  usbp->in_params[config->bulk_in - 1U]   = mdup;
  usbp->out_params[config->bulk_out - 1U] = mdup;

  mdup->config = config;
  mdup->state = MDU_READY;
  osalSysUnlock();
}

/**
 * @brief   Stops the driver.
 * @details Any thread waiting on the driver's queues will be awakened with
 *          the message @p MSG_RESET.
 *
 * @param[in] mdup      pointer to a @p MidiUSBDriver object
 *
 * @api
 */
void mduStop(MidiUSBDriver *mdup) {
  USBDriver *usbp = mdup->config->usbp;

  osalDbgCheck(mdup != NULL);

  osalSysLock();

  osalDbgAssert((mdup->state == MDU_STOP) || (mdup->state == MDU_READY),
                "invalid state");

  /* Driver in stopped state.*/
  usbp->in_params[mdup->config->bulk_in - 1U]   = NULL;
  usbp->out_params[mdup->config->bulk_out - 1U] = NULL;

  mdup->config = NULL;
  mdup->state  = MDU_STOP;

  /* Enforces a disconnection.*/
  chnAddFlagsI(mdup, CHN_DISCONNECTED);
  ibqResetI(&mdup->ibqueue);
  obqResetI(&mdup->obqueue);
  osalOsRescheduleS();

  osalSysUnlock();
}

/**
 * @brief   USB device suspend handler.
 * @details Generates a @p CHN_DISCONNECT event and puts queues in
 *          non-blocking mode, this way the application cannot get stuck
 *          in the middle of an I/O operations.
 * @note    If this function is not called from an ISR then an explicit call
 *          to @p osalOsRescheduleS() in necessary afterward.
 *
 * @param[in] mdup      pointer to a @p MidiUSBDriver object
 *
 * @iclass
 */
void mduSuspendHookI(MidiUSBDriver *mdup) {

  /* Avoiding events spam.*/
  if(bqIsSuspendedX(&mdup->ibqueue) && bqIsSuspendedX(&mdup->obqueue)) {
    return;
  }
  chnAddFlagsI(mdup, CHN_DISCONNECTED);
  bqSuspendI(&mdup->ibqueue);
  bqSuspendI(&mdup->obqueue);
}

/**
 * @brief   USB device wakeup handler.
 * @details Generates a @p CHN_CONNECT event and resumes normal queues
 *          operations.
 *
 * @note    If this function is not called from an ISR then an explicit call
 *          to @p osalOsRescheduleS() in necessary afterward.
 *
 * @param[in] mdup      pointer to a @p MidiUSBDriver object
 *
 * @iclass
 */
void mduWakeupHookI(MidiUSBDriver *mdup) {

  chnAddFlagsI(mdup, CHN_CONNECTED);
  bqResumeX(&mdup->ibqueue);
  bqResumeX(&mdup->obqueue);
}

/**
 * @brief   USB device configured handler.
 *
 * @param[in] mdup      pointer to a @p MidiUSBDriver object
 *
 * @iclass
 */
void mduConfigureHookI(MidiUSBDriver *mdup) {

  ibqResetI(&mdup->ibqueue);
  bqResumeX(&mdup->ibqueue);
  obqResetI(&mdup->obqueue);
  bqResumeX(&mdup->obqueue);
  chnAddFlagsI(mdup, CHN_CONNECTED);
  (void) mdu_start_receive(mdup);
}

/**
 * @brief   Default requests hook.
 * @details Applications wanting to use the Midi over USB driver can use
 *          this function as requests hook in the USB configuration.
 *          The following requests are emulated:
 *          - CDC_GET_LINE_CODING.
 *          - CDC_SET_LINE_CODING.
 *          - CDC_SET_CONTROL_LINE_STATE.
 *          .
 *
 * @param[in] usbp      pointer to the @p USBDriver object
 * @return              The hook status.
 * @retval true         Message handled internally.
 * @retval false        Message not handled.
 */
bool mduRequestsHook(USBDriver *usbp) {

  if ((usbp->setup[0] & USB_RTYPE_TYPE_MASK) == USB_RTYPE_TYPE_CLASS) {
    switch (usbp->setup[1]) {

    }
  }
  return false;
}

/**
 * @brief   SOF handler.
 * @details The SOF interrupt is used for automatic flushing of incomplete
 *          buffers pending in the output queue.
 *
 * @param[in] mdup      pointer to a @p MidiUSBDriver object
 *
 * @iclass
 */
void mduSOFHookI(MidiUSBDriver *mdup) {

  /* If the USB driver is not in the appropriate state then transactions
     must not be started.*/
  if ((usbGetDriverStateI(mdup->config->usbp) != USB_ACTIVE) ||
      (mdup->state != MDU_READY)) {
    return;
  }

  /* If there is already a transaction ongoing then another one cannot be
     started.*/
  if (usbGetTransmitStatusI(mdup->config->usbp, mdup->config->bulk_in)) {
    return;
  }

  /* Checking if there only a buffer partially filled, if so then it is
     enforced in the queue and transmitted.*/
  if (obqTryFlushI(&mdup->obqueue)) {
    size_t n;
    uint8_t *buf = obqGetFullBufferI(&mdup->obqueue, &n);

    osalDbgAssert(buf != NULL, "queue is empty");

    usbStartTransmitI(mdup->config->usbp, mdup->config->bulk_in, buf, n);
  }
}

/**
 * @brief   Default data transmitted callback.
 * @details The application must use this function as callback for the IN
 *          data endpoint.
 *
 * @param[in] usbp      pointer to the @p USBDriver object
 * @param[in] ep        IN endpoint number
 */
void mduDataTransmitted(USBDriver *usbp, usbep_t ep) {
  uint8_t *buf;
  size_t n;
  MidiUSBDriver *mdup = usbp->in_params[ep - 1U];

  if (mdup == NULL) {
    return;
  }

  osalSysLockFromISR();

  /* Signaling that space is available in the output queue.*/
  chnAddFlagsI(mdup, CHN_OUTPUT_EMPTY);

  /* Freeing the buffer just transmitted, if it was not a zero size packet.*/
  if (usbp->epc[ep]->in_state->txsize > 0U) {
    obqReleaseEmptyBufferI(&mdup->obqueue);
  }

  /* Checking if there is a buffer ready for transmission.*/
  buf = obqGetFullBufferI(&mdup->obqueue, &n);

  if (buf != NULL) {
    /* The endpoint cannot be busy, we are in the context of the callback,
       so it is safe to transmit without a check.*/
    usbStartTransmitI(usbp, ep, buf, n);
  }
  else if ((usbp->epc[ep]->in_state->txsize > 0U) &&
           ((usbp->epc[ep]->in_state->txsize &
            ((size_t)usbp->epc[ep]->in_maxsize - 1U)) == 0U)) {
    /* Transmit zero sized packet in case the last one has maximum allowed
       size. Otherwise the recipient may expect more data coming soon and
       not return buffered data to app. See section 5.8.3 Bulk Transfer
       Packet Size Constraints of the USB Specification document.*/
    usbStartTransmitI(usbp, ep, usbp->setup, 0);

  }
  else {
    /* Nothing to transmit.*/
  }

  osalSysUnlockFromISR();
}

/**
 * @brief   Default data received callback.
 * @details The application must use this function as callback for the OUT
 *          data endpoint.
 *
 * @param[in] usbp      pointer to the @p USBDriver object
 * @param[in] ep        OUT endpoint number
 */
void mduDataReceived(USBDriver *usbp, usbep_t ep) {
  size_t size;
  MidiUSBDriver *mdup = usbp->out_params[ep - 1U];

  if (mdup == NULL) {
    return;
  }

  osalSysLockFromISR();

  /* Checking for zero-size transactions.*/
  size = usbGetReceiveTransactionSizeX(mdup->config->usbp,
                                       mdup->config->bulk_out);
  if (size > (size_t)0) {
    /* Signaling that data is available in the input queue.*/
    chnAddFlagsI(mdup, CHN_INPUT_AVAILABLE);

    /* Posting the filled buffer in the queue.*/
    ibqPostFullBufferI(&mdup->ibqueue, size);
  }

  /* The endpoint cannot be busy, we are in the context of the callback,
     so a packet is in the buffer for sure. Trying to get a free buffer
     for the next transaction.*/
  (void) mdu_start_receive(mdup);

  osalSysUnlockFromISR();
}




#endif /* HAL_USE_MIDI_USB == TRUE */

/** @} */

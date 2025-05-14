/*
 * mudi_rotary_encoders.c
 *
 *  Created on: 6 lug 2023
 *      Author: carme
 */

#include "mudi.h"

extern mudi_config_t *config_ptr;

// 1->2 UP
// 2->1 DOWN
uint8_t current_enabled_encoder;
uint8_t current_enabled_group;

//uint8_t encoder_status[8];
//uint8_t encoder_line_a_status[8];
//uint8_t encoder_line_b_status[8];
//time_msecs_t encoder_line_a_time[8];
//time_msecs_t encoder_line_b_time[8];

static virtual_timer_t enc_vt;

void _rotary_encoders_update_status(void);
void _rotary_encoders_enable_mux_channel(uint8_t ch_num);

void _rotary_encoders_update_status() {

  switch (config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder]) {
  case (MUDI_ROTARY_ENCODER_STATUS_IDLE): {
    if (config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_status[current_enabled_encoder]) {
      config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_DECREASING;
      config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_time[current_enabled_encoder] = chTimeI2MS(chVTGetSystemTimeX());
    }
    if (config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_status[current_enabled_encoder]) {
      config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_INCREASING;
      config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_time[current_enabled_encoder] = chTimeI2MS(chVTGetSystemTimeX());
    }
    break;
  }
  case (MUDI_ROTARY_ENCODER_STATUS_DECREASING): {
    if (config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_status[current_enabled_encoder]) {
      time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
      time_msecs_t elapsed = now - config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_time[current_enabled_encoder];

      if (elapsed > MUDI_ROTARY_ENCODER_DEBOUNCE_TIME_MS) {
        if (elapsed > MUDI_ROTARY_ENCODER_MAX_GAIN_MS) {
          elapsed = MUDI_ROTARY_ENCODER_MAX_GAIN_MS;
        }
        else if (elapsed < MUDI_ROTARY_ENCODER_MIN_GAIN_MS) {
          elapsed = MUDI_ROTARY_ENCODER_MIN_GAIN_MS;
        }
        if (current_enabled_encoder
            < config_ptr->rotary_encoders_config.groups[current_enabled_group].num_encoders) {
          mudi_message_t msg;
          msg.sender = MUDI_ROTARY_ENCODERS_MODULE_ID;
          msg.messageCode = MUDI_MSG_CODE_ROTARY_ENCODER_EVENT;
          msg.msg_data[0] = current_enabled_encoder;
          msg.msg_data[1] = current_enabled_group;
          msg.msg_data[2] = MUDI_ROTARY_ENCODER_UP;
          msg.msg_data[3] = elapsed;
          msg.msg_len = 4;
          mudi_engine_send_message(&msg, 1);
        }
        config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_MSG_SENT;
      }
    }
    else {
      if (!config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_status[current_enabled_encoder]) {
        config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_IDLE;
      }
    }
    break;
  }
  case (MUDI_ROTARY_ENCODER_STATUS_INCREASING): {
    if (config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_status[current_enabled_encoder]) {
      time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
      time_msecs_t elapsed = now - config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_time[current_enabled_encoder];

      if (elapsed > MUDI_ROTARY_ENCODER_DEBOUNCE_TIME_MS) {
        if (elapsed > MUDI_ROTARY_ENCODER_MAX_GAIN_MS) {
          elapsed = MUDI_ROTARY_ENCODER_MAX_GAIN_MS;
        }
        else if (elapsed < MUDI_ROTARY_ENCODER_MIN_GAIN_MS) {
          elapsed = MUDI_ROTARY_ENCODER_MIN_GAIN_MS;
        }
        if (current_enabled_encoder < config_ptr->rotary_encoders_config.groups[current_enabled_group].num_encoders) {
          mudi_message_t msg;
          msg.sender = MUDI_ROTARY_ENCODERS_MODULE_ID;
          msg.messageCode = MUDI_MSG_CODE_ROTARY_ENCODER_EVENT;
          msg.msg_data[0] = current_enabled_encoder;
          msg.msg_data[1] = current_enabled_group;
          msg.msg_data[2] = MUDI_ROTARY_ENCODER_DOWN;
          msg.msg_data[3] = elapsed;
          msg.msg_len = 4;
          mudi_engine_send_message(&msg, 1);
        }
        config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_MSG_SENT;
      }
    }
    else {
      if (!config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_status[current_enabled_encoder]) {
        config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_IDLE;
      }
    }
    break;
  }
  case (MUDI_ROTARY_ENCODER_STATUS_MSG_SENT): {
    if (!config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_status[current_enabled_encoder]
        && !config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_status[current_enabled_encoder]) {
      config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_status[current_enabled_encoder] = MUDI_ROTARY_ENCODER_STATUS_IDLE;
    }
    break;
  }
  }
}

void _rotary_encoders_enable_mux_channel(uint8_t ch_num) {
  if (ch_num & 0b00000001) {
    palSetLine(config_ptr->rotary_encoders_config.mux_a_line);
  }
  else {
    palClearLine(config_ptr->rotary_encoders_config.mux_a_line);
  }

  if ((ch_num >> 1) & 0b00000001) {
    palSetLine(config_ptr->rotary_encoders_config.mux_b_line);
  }
  else {
    palClearLine(config_ptr->rotary_encoders_config.mux_b_line);
  }

  if ((ch_num >> 2) & 0b00000001) {
    palSetLine(config_ptr->rotary_encoders_config.mux_c_line);
  }
  else {
    palClearLine(config_ptr->rotary_encoders_config.mux_c_line);
  }
}

void _rotary_encoders_enc_cb(GPTDriver *gptp) {
  (void)gptp;

  chSysLockFromISR();

  //Enable i-line
  _rotary_encoders_enable_mux_channel(current_enabled_encoder);

  for (uint8_t y = 0; y < config_ptr->rotary_encoders_config.num_groups; y++) {
    //Read A,B values
    current_enabled_group = y;
    config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_a_status[current_enabled_encoder] = palReadLine(config_ptr->rotary_encoders_config.groups[current_enabled_group].enc_a_line);
    config_ptr->rotary_encoders_config.groups[current_enabled_group].encoder_line_b_status[current_enabled_encoder] = palReadLine(config_ptr->rotary_encoders_config.groups[current_enabled_group].enc_b_line);

    //Call Update Status
    _rotary_encoders_update_status();
  }
  if (current_enabled_encoder == 7) {
    current_enabled_encoder = 0;
  }
  else {
    current_enabled_encoder++;
  }

  chVTSetI(&enc_vt, MUDI_ROTARY_ENCODER_SCAN_PERIOD, (vtfunc_t)_rotary_encoders_enc_cb, NULL);
  chSysUnlockFromISR();
}

static void _rotary_encoders_int_line_callBack(void *arg) {
  chSysLockFromISR();
  //current_enabled_group = (uint8_t)arg;
  chSysUnlockFromISR();
}

void mudi_rotary_encoders_start() {
  chVTObjectInit(&enc_vt);

  //Abilito un timer che comincia a campionare le linee A e B
  chVTSet(&enc_vt, MUDI_ROTARY_ENCODER_SCAN_PERIOD,
          (vtfunc_t)_rotary_encoders_enc_cb, NULL);

  for (uint8_t y = 0; y < config_ptr->rotary_encoders_config.num_groups; y++) {
    palEnableLineEvent(
        config_ptr->rotary_encoders_config.groups[y].interrupt_line,
        PAL_EVENT_MODE_BOTH_EDGES);
    palSetLineCallback(
        config_ptr->rotary_encoders_config.groups[y].interrupt_line,
        _rotary_encoders_int_line_callBack, y);
  }
}

void mudi_rotary_encoders_init() {
  for (uint8_t g = 0; g < config_ptr->rotary_encoders_config.num_groups; g++) {
    for (uint8_t y = 0; y < 8; y++) {
      config_ptr->rotary_encoders_config.groups[g].encoder_status[y] = MUDI_ROTARY_ENCODER_STATUS_IDLE;
    }
  }

  current_enabled_encoder = 0;
  current_enabled_group = 0;
}

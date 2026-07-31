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

/*
 * Quadrature transition table, indexed [prev_ab][curr_ab] with ab = (A<<1)|B.
 * +1 = one sub-step in the UP direction (A leads B), -1 = DOWN (B leads A),
 * 0 = no change, or an ambiguous 00<->11 / 01<->10 "diagonal" jump (a skipped
 * state or contact bounce, which carries no reliable direction and must not be
 * counted). Preserves the legacy mapping "A-leads => UP, B-leads => DOWN", so
 * slow rotation decodes exactly as before; only the fast/aliased case changes.
 */
static const int8_t _enc_quadrature_lut[4][4] = {
  /* prev 00 */ {  0, -1, +1,  0 },
  /* prev 01 */ { +1,  0,  0, -1 },
  /* prev 10 */ { -1,  0,  0, +1 },
  /* prev 11 */ {  0, +1, -1,  0 },
};

/*
 * A clean detent traverses four sub-steps (00->10->11->01->00 for UP), so a
 * full excursion accumulates +/-4. An aliased detent that skips one sampled
 * state still yields >= 2, while a single spurious sub-step from a bounce
 * yields 1 and is rejected. Emit at this magnitude on the return to rest.
 */
#define MUDI_ROTARY_ENCODER_EMIT_THRESHOLD  2

/*
 * Transition-based quadrature decoder (replaces the old edge-order FSM).
 *
 * The old FSM guessed direction from whichever of A/B it first saw high and,
 * on a tie (both lines already high in one sample, i.e. a fast rotation that
 * aliased 00 -> 11 directly), always defaulted to DOWN. That made rapid UP
 * rotation intermittently "bounce back" while rapid DOWN happened to be right.
 *
 * Instead we accumulate the signed quadrature sub-step on every line change and
 * emit one detent, with the sign of the accumulated motion, when the encoder
 * settles back to the 00 rest state. The ambiguous 00 -> 11 jump contributes 0
 * and is disambiguated by the following edge (11 -> 01 or 11 -> 10), so fast UP
 * now decodes correctly without regressing fast DOWN. Bounces net to ~0 and are
 * rejected by the emit threshold. Gain (inter-detent interval) is unchanged.
 */
void _rotary_encoders_update_status() {
  mudi_rotary_encoders_group_t *grp =
      &config_ptr->rotary_encoders_config.groups[current_enabled_group];
  uint8_t enc = current_enabled_encoder;

  /* Current 2-bit line state: (A<<1)|B. The detent rest state is 00. */
  uint8_t curr_ab = (grp->encoder_line_a_status[enc] ? 0x02U : 0x00U)
                  | (grp->encoder_line_b_status[enc] ? 0x01U : 0x00U);
  uint8_t prev_ab = grp->encoder_prev_ab[enc];

  if (curr_ab == prev_ab) {
    return;   /* no line transition since the previous sample */
  }
  grp->encoder_prev_ab[enc] = curr_ab;

  int8_t accum = grp->encoder_accum[enc] + _enc_quadrature_lut[prev_ab][curr_ab];
  if (accum > 100)  { accum = 100; }    /* defensive clamp (unreachable by hand) */
  if (accum < -100) { accum = -100; }
  grp->encoder_accum[enc] = accum;

  /* One detent = one 00 -> ... -> 00 excursion: only act on the return to rest. */
  if (curr_ab != 0x00U) {
    return;
  }
  grp->encoder_accum[enc] = 0;

  uint8_t direction;
  if (accum >= MUDI_ROTARY_ENCODER_EMIT_THRESHOLD) {
    direction = MUDI_ROTARY_ENCODER_UP;
  }
  else if (accum <= -MUDI_ROTARY_ENCODER_EMIT_THRESHOLD) {
    direction = MUDI_ROTARY_ENCODER_DOWN;
  }
  else {
    return;   /* incomplete excursion / bounce: not a detent */
  }

  if (enc >= grp->num_encoders) {
    return;
  }

  /* Gain = interval since this encoder's previous emitted detent: a robust
   * rotation-speed proxy (small interval => fast rotation). The first detent
   * after idle yields a large interval => clamped to MAX => slowest step. */
  time_msecs_t now = chTimeI2MS(chVTGetSystemTimeX());
  time_msecs_t gain = now - grp->encoder_last_event_time[enc];
  grp->encoder_last_event_time[enc] = now;
  if (gain > MUDI_ROTARY_ENCODER_MAX_GAIN_MS) {
    gain = MUDI_ROTARY_ENCODER_MAX_GAIN_MS;
  }
  else if (gain < MUDI_ROTARY_ENCODER_MIN_GAIN_MS) {
    gain = MUDI_ROTARY_ENCODER_MIN_GAIN_MS;
  }

  mudi_message_t msg;
  msg.sender = MUDI_ROTARY_ENCODERS_MODULE_ID;
  msg.messageCode = MUDI_MSG_CODE_ROTARY_ENCODER_EVENT;
  msg.msg_data[0] = enc;
  msg.msg_data[1] = current_enabled_group;
  msg.msg_data[2] = direction;
  msg.msg_data[3] = (uint8_t)gain;
  msg.msg_len = 4;
  mudi_engine_send_message(&msg, 1);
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

  /*
   * The mux already points at current_enabled_encoder: it was selected at the
   * end of the previous callback (or in mudi_rotary_encoders_start for the very
   * first iteration), so the channel has had a full MUDI_ROTARY_ENCODER_SCAN_PERIOD
   * to settle through the mux propagation delay and the A/B line RC. Sampling it
   * now avoids reading an in-transit level right after switching channel.
   */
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

  /*
   * Select the next encoder on the mux now, at the end of the callback, so the
   * channel has the whole scan period to settle before it is sampled above on
   * the next iteration.
   */
  _rotary_encoders_enable_mux_channel(current_enabled_encoder);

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

  /*
   * Pre-select the first encoder on the mux so that, by the time the first scan
   * callback fires (after one scan period), the channel has already settled and
   * the first A/B sample is valid.
   */
  _rotary_encoders_enable_mux_channel(current_enabled_encoder);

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
      /* Quadrature decoder starts at the 00 rest state with an empty accumulator. */
      config_ptr->rotary_encoders_config.groups[g].encoder_prev_ab[y] = 0U;
      config_ptr->rotary_encoders_config.groups[g].encoder_accum[y] = 0;
      /* 0 => first detent after boot measures a large interval => slow (step 1) */
      config_ptr->rotary_encoders_config.groups[g].encoder_last_event_time[y] = 0;
    }
  }

  current_enabled_encoder = 0;
  current_enabled_group = 0;
}

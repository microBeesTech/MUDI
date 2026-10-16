/*
 * mudi_rotary_encoders.c
 *
 *  Created on: 6 lug 2023
 *      Author: carme
 */

#include "mudi.h"

/*
 * The scan sweep below runs in ISR context at a few kHz. Products that build
 * at -O0 for debuggability pay roughly 3x for it (measured on AQ64: the
 * per-group sampling loop compiles to 52 instructions at -O0 against 14 at
 * -O2, taking one sweep from ~53 us to ~18 us, i.e. 18% of a 72 MHz core
 * against 6%), which is a build-flag artefact rather than anything about the
 * algorithm. Optimise this translation unit regardless, and let a board opt
 * out when it needs to single-step through the decoder.
 */
#if !defined(MUDI_ROTARY_ENCODERS_KEEP_PROJECT_OPT)
#pragma GCC optimize("O2")
#endif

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

/* Number of scan sweeps still to be run at the fast rate; 0 == idle rate.
 * Refilled by any detected line transition and by the hardware activity
 * interrupt. A plain counter (rather than a deadline) keeps the check in the
 * scan callback free of wrap-around reasoning. */
static uint16_t enc_fast_left;
static uint16_t enc_fast_reload;

static void _rotary_encoders_enc_cb(void *arg);
static void _rotary_encoders_update_status(mudi_rotary_encoders_group_t *grp,
                                           uint8_t group, uint8_t enc,
                                           uint8_t prev_ab, uint8_t curr_ab);
static void _rotary_encoders_enable_mux_channel(uint8_t ch_num);

/*
 * Scan rate configuration.
 *
 * The mux is swept in full (all 8 channels) on every callback, so the
 * per-encoder sample period equals the callback period. Configs that only
 * define the legacy MUDI_ROTARY_ENCODER_SCAN_PERIOD (which used to be the
 * *per-channel* period, i.e. 8x shorter than the per-encoder rate) keep
 * building and simply get a uniform rate.
 */
#if !defined(MUDI_ROTARY_ENCODER_SCAN_PERIOD_FAST)
#define MUDI_ROTARY_ENCODER_SCAN_PERIOD_FAST      MUDI_ROTARY_ENCODER_SCAN_PERIOD
#endif
#if !defined(MUDI_ROTARY_ENCODER_SCAN_PERIOD_IDLE)
#define MUDI_ROTARY_ENCODER_SCAN_PERIOD_IDLE      MUDI_ROTARY_ENCODER_SCAN_PERIOD_FAST
#endif
#if !defined(MUDI_ROTARY_ENCODER_ACTIVITY_TIMEOUT_MS)
#define MUDI_ROTARY_ENCODER_ACTIVITY_TIMEOUT_MS   200U
#endif

/*
 * Minimum settling allowance after switching the mux channel, before A/B are
 * sampled again.
 *
 * The RC filter sits on the encoder side of the mux, so switching channel does
 * not have to charge it: what settles here is only the mux propagation delay
 * (tens of ns) plus the redistribution of charge onto the output-side stray
 * capacitance through the 10k line pull-up - a couple of hundred ns on the AQ64
 * hardware. This is a floor, not the whole window: the sweep advances the
 * channel before decoding the sample it just took, so the decode pass adds
 * roughly another microsecond on top.
 */
#if !defined(MUDI_ROTARY_ENCODER_MUX_SETTLE_NS)
#define MUDI_ROTARY_ENCODER_MUX_SETTLE_NS         400U
#endif

#if (PORT_SUPPORTS_RT == TRUE) && defined(STM32_SYSCLK)
#define _rotary_encoders_mux_settle()                                         \
  chSysPolledDelayX(((STM32_SYSCLK / 1000000UL) *                             \
                     MUDI_ROTARY_ENCODER_MUX_SETTLE_NS + 999UL) / 1000UL)
#else
/* Fallback: a short bounded spin. Deliberately volatile so it survives -O2. */
#define _rotary_encoders_mux_settle()                                         \
  do {                                                                        \
    for (volatile uint32_t _s = 0; _s < 8U; _s++) { }                         \
  } while (false)
#endif

/*
 * Quadrature transition table, indexed [prev_ab][curr_ab] with ab = (A<<1)|B.
 * +1 = one sub-step in the UP direction (A leads B), -1 = DOWN (B leads A),
 * 0 = no change, or an ambiguous 00<->11 / 01<->10 "diagonal" jump (a skipped
 * state or contact bounce, which carries no reliable direction and must not be
 * counted). Preserves the legacy mapping "A-leads => UP, B-leads => DOWN".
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
 * Transition-based quadrature decoder.
 *
 * We accumulate the signed quadrature sub-step on every line change and emit
 * one detent, with the sign of the accumulated motion, when the encoder settles
 * back to the 00 rest state. Bounces net to ~0 and are rejected by the emit
 * threshold. Gain (inter-detent interval) is unchanged.
 *
 * A skipped state (sampled sequence 00->11 instead of 00->10->11) scores 0 and
 * is NOT reconstructed from the previously decoded direction. It does not need
 * to be: the emit threshold of 2 already tolerates one unobserved state per
 * excursion, and offline simulation of the sampled waveform shows that
 * inferring a direction for those jumps changes no outcome anywhere between 10
 * and 50 rev/s, ideal or with 15% A/B phase skew, while it does turn a
 * simultaneous two-line glitch at rest into a phantom detent. Undersampling is
 * fixed at the source, by the scan rate, not papered over here.
 *
 * Called only when the 2-bit line state (ab = (A<<1)|B, rest = 00) actually
 * changed; the sweep filters the overwhelmingly common "nothing moved" case
 * itself rather than paying a call into here twenty times per sweep.
 */
static void _rotary_encoders_update_status(mudi_rotary_encoders_group_t *grp,
                                           uint8_t group, uint8_t enc,
                                           uint8_t prev_ab, uint8_t curr_ab) {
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

  /* Gain = interval since this encoder's previous emitted detent: a robust
   * rotation-speed proxy (small interval => fast rotation). The first detent
   * after idle yields a large interval => clamped to MAX => slowest step.
   * The interval is clamped in ticks before the ms conversion, which would
   * otherwise overflow after a few minutes of inactivity and report a
   * spuriously fast rotation. */
  systime_t now = chVTGetSystemTimeX();
  sysinterval_t elapsed = chTimeDiffX(grp->encoder_last_event_time[enc], now);
  grp->encoder_last_event_time[enc] = now;

  if (elapsed > TIME_MS2I(MUDI_ROTARY_ENCODER_MAX_GAIN_MS)) {
    elapsed = TIME_MS2I(MUDI_ROTARY_ENCODER_MAX_GAIN_MS);
  }
  time_msecs_t gain = chTimeI2MS(elapsed);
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
  msg.msg_data[1] = group;
  msg.msg_data[2] = direction;
  msg.msg_data[3] = (uint8_t)gain;
  msg.msg_len = 4;
  mudi_engine_send_message(&msg, 1);
}

/*
 * The three select lines are cached by mudi_rotary_encoders_init(): this runs
 * eight times per sweep inside an ISR, and reading them from the config would
 * walk config_ptr -> rotary_encoders_config on every one of those.
 */
static ioline_t mux_a_line, mux_b_line, mux_c_line;

static void _rotary_encoders_enable_mux_channel(uint8_t ch_num) {
  if (ch_num & 0b00000001) {
    palSetLine(mux_a_line);
  }
  else {
    palClearLine(mux_a_line);
  }

  if ((ch_num >> 1) & 0b00000001) {
    palSetLine(mux_b_line);
  }
  else {
    palClearLine(mux_b_line);
  }

  if ((ch_num >> 2) & 0b00000001) {
    palSetLine(mux_c_line);
  }
  else {
    palClearLine(mux_c_line);
  }
}

/*
 * One full sweep: every mux channel, every group. The mux select lines are
 * shared by all groups, so a single pass over the 8 channels samples every
 * encoder in the system; the per-encoder sample period is therefore the
 * callback period rather than eight times it, which is what the previous
 * one-channel-per-callback scheme cost.
 *
 * The channel is advanced immediately after sampling and before decoding, so
 * the mux settles while the decoder runs rather than while the ISR sits in a
 * delay loop. The explicit settle is what guarantees the minimum window; the
 * decode pass only widens it.
 */
static bool _rotary_encoders_sweep(void) {
  mudi_rotary_encoders_config_t *cfg = &config_ptr->rotary_encoders_config;
  mudi_rotary_encoders_group_t *grp[8];
  uint8_t num_groups = cfg->num_groups;
  uint8_t line_a[8], line_b[8];
  bool moved = false;

  for (uint8_t g = 0; g < num_groups; g++) {
    grp[g] = &cfg->groups[g];
  }

  /* The mux is left pointing at channel 0 by the previous sweep. */
  for (uint8_t ch = 0; ch < 8U; ch++) {
    for (uint8_t g = 0; g < num_groups; g++) {
      line_a[g] = palReadLine(grp[g]->enc_a_line);
      line_b[g] = palReadLine(grp[g]->enc_b_line);
    }

    _rotary_encoders_enable_mux_channel((uint8_t)((ch + 1U) & 0x07U));
    _rotary_encoders_mux_settle();

    current_enabled_encoder = ch;
    for (uint8_t g = 0; g < num_groups; g++) {
      if (ch >= grp[g]->num_encoders) {
        continue;   /* channel not populated in this group */
      }

      current_enabled_group = g;
      grp[g]->encoder_line_a_status[ch] = line_a[g];
      grp[g]->encoder_line_b_status[ch] = line_b[g];

      /* 2-bit line state, rest = 00. Almost every sample of almost every
       * encoder is unchanged, so that case is settled here and never reaches
       * the decoder. */
      uint8_t curr_ab = (uint8_t)((line_a[g] ? 0x02U : 0x00U)
                                | (line_b[g] ? 0x01U : 0x00U));
      uint8_t prev_ab = grp[g]->encoder_prev_ab[ch];

      if (curr_ab != prev_ab) {
        _rotary_encoders_update_status(grp[g], g, ch, prev_ab, curr_ab);
        moved = true;
      }
    }
  }

  return moved;
}

static void _rotary_encoders_enc_cb(void *arg) {
  (void)arg;

  chSysLockFromISR();

  if (_rotary_encoders_sweep()) {
    enc_fast_left = enc_fast_reload;
  }

  sysinterval_t period;
  if (enc_fast_left > 0U) {
    enc_fast_left--;
    period = MUDI_ROTARY_ENCODER_SCAN_PERIOD_FAST;
  }
  else {
    period = MUDI_ROTARY_ENCODER_SCAN_PERIOD_IDLE;
  }

  chVTSetI(&enc_vt, period, _rotary_encoders_enc_cb, NULL);
  chSysUnlockFromISR();
}

/*
 * Hardware activity detector. On AQ64 each group's interrupt line is an
 * AC-coupled, diode-OR'd, Schmitt-buffered image of the group's B lines: it
 * says "something in this group moved" but carries no per-encoder and no
 * direction information, so it cannot decode anything on its own. What it is
 * good for is leaving the idle rate immediately instead of up to one idle
 * period later - which is precisely the first detents of an impulsive flick.
 *
 * The timer is only re-armed when coming out of idle: re-arming on every edge
 * would push the next sweep further out on each interrupt and, during a fast
 * rotation, starve the scanner it is supposed to be helping.
 */
static void _rotary_encoders_int_line_callBack(void *arg) {
  (void)arg;

  chSysLockFromISR();

  bool was_idle = (enc_fast_left == 0U);
  enc_fast_left = enc_fast_reload;

  if (was_idle) {
    chVTResetI(&enc_vt);
    chVTSetI(&enc_vt, MUDI_ROTARY_ENCODER_SCAN_PERIOD_FAST,
             _rotary_encoders_enc_cb, NULL);
  }

  chSysUnlockFromISR();
}

void mudi_rotary_encoders_start() {
  chVTObjectInit(&enc_vt);

  /* The sweep expects to find the mux already on channel 0 (it leaves it there
   * when it ends); point it there once so the very first sweep does not
   * attribute another channel's levels to encoder 0. */
  _rotary_encoders_enable_mux_channel(0U);

  chVTSet(&enc_vt, MUDI_ROTARY_ENCODER_SCAN_PERIOD_IDLE,
          _rotary_encoders_enc_cb, NULL);

  for (uint8_t y = 0; y < config_ptr->rotary_encoders_config.num_groups; y++) {
    palEnableLineEvent(
        config_ptr->rotary_encoders_config.groups[y].interrupt_line,
        PAL_EVENT_MODE_BOTH_EDGES);
    palSetLineCallback(
        config_ptr->rotary_encoders_config.groups[y].interrupt_line,
        _rotary_encoders_int_line_callBack, (void *)(uint32_t)y);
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

  mux_a_line = config_ptr->rotary_encoders_config.mux_a_line;
  mux_b_line = config_ptr->rotary_encoders_config.mux_b_line;
  mux_c_line = config_ptr->rotary_encoders_config.mux_c_line;

  current_enabled_encoder = 0;
  current_enabled_group = 0;

  /* Sweeps to keep running at the fast rate after the last detected motion. */
  enc_fast_reload = (uint16_t)(TIME_MS2I(MUDI_ROTARY_ENCODER_ACTIVITY_TIMEOUT_MS)
                               / (sysinterval_t)MUDI_ROTARY_ENCODER_SCAN_PERIOD_FAST);
  if (enc_fast_reload == 0U) {
    enc_fast_reload = 1U;
  }
  enc_fast_left = 0U;
}

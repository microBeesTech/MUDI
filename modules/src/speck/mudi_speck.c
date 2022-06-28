/*
 * mudi_speck.c
 *
 *  Created on: 03/mar/2022
 *      Author: MarcoLetteri
 */

#include "mudi.h"

//------------- Speck ------------------------

static uint32_t roundkey[ROUNDS];

inline static void speck_round(uint32_t* a, uint32_t* b, const uint32_t key) {
  *a = key ^ (__ror32(*a, 8) + *b);
  *b = *a ^ __rol32(*b, 3);
}

inline static void speck_back(uint32_t* a, uint32_t* b, const uint32_t key) {
  *b = __ror32(*b ^ *a, 3);
  *a = __rol32((key ^ *a) - *b, 8);
}

void mudi_speck_encrypt(uint32_t* out, const uint32_t* in) {
  uint32_t A = in[0];
  uint32_t B = in[1];
  for (int i = 0; i < ROUNDS; i++) {
    speck_round(&B, &A, roundkey[i]);
  }
  out[0] = A;
  out[1] = B;
}

void mudi_speck_decrypt(uint32_t* out, const uint32_t* in) {
  uint32_t A = in[0];
  uint32_t B = in[1];
  for (int i = ROUNDS - 1; i >= 0; i--) {
    speck_back(&B, &A, roundkey[i]);
  }
  out[0] = A;
  out[1] = B;
}

void mudi_speck_init(void) {
  uint8_t key[16] = {0x00, 0x01, 0x02, 0x03, 0x08, 0x09, 0x0A, 0x0B, 0x10, 0x11, 0x12, 0x13, 0x18, 0x19, 0x1A, 0x1B};
  uint32_t K[4];
  memcpy(K, key, 16);
  for (int i = 0, j = 0; i < ROUNDS; i++) {
    roundkey[i] = K[0];
    if (++j > 3)
      j = 1;
    speck_round(&K[j], &K[0], i);
  }
}

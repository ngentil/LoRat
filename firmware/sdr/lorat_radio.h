/* LoRat: sending pips with the PHY's test tone, and the radio's limits. Added to esp32-sdr-trx's radio.c. */
#pragma once
#include <stdint.h>

#define LORAT_MIN_HZ 2402000000u        /* the band: everything sent stays inside 2402 to 2449 MHz */
#define LORAT_MAX_HZ 2449000000u
#define LORAT_SPUR_HZ 2440000000u       /* the chip's own spur */
#define LORAT_SPUR_GAP_HZ 1000000u      /* keep 1 MHz away from it */
#define LORAT_RX_OFFSET_HZ 62500u       /* the receiver's LO sits this far below spot 64, off the DC spike */
#define LORAT_PIP_CYCLES 524288u        /* 65536 / 30 MHz at 240 MHz */
#define LORAT_MIN_DBM 0                 /* by the maker's scale: start here */
#define LORAT_MAX_DBM 20                /* and never above */
#define LORAT_TONE_MS 2000u             /* a test tone stops by itself */

/* Works out spot 64's frequency near want_hz, so that its PLL low byte is 128 and spots 0 to 127 are 64 to 191. 0 if
 * any spot would be outside the band or within 1 MHz of 2440 MHz. */
int lorat_plan(uint32_t want_hz, uint32_t *fc_hz);
uint32_t lorat_rx_lo(void);
/* Sends nsym symbols of 64 pips, the first pip starting at start_cycle (CPU cycles). Stops the receiver and sets it up
 * again. Returns 0, 1 if it started late, or negative if the radio failed. */
int lorat_send(const uint8_t (*spots)[64], int nsym, int dbm, uint32_t start_cycle, uint32_t *ended_cycle);
int lorat_tone(int spot, int dbm, uint32_t ms);
void lorat_turnround(uint32_t *prep_us, uint32_t *restore_us, uint32_t *prep_max_us, uint32_t *restore_max_us);
int lorat_temp_x10(void);

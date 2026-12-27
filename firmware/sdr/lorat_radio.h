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
#define LORAT_BOOST_MAX 14              /* steps past the maker's own setting for its tone: see lorat_tone() */

/* Works out spot 64's frequency near want_hz, so that its PLL low byte is 128 and spots 0 to 127 are 64 to 191. 0 if
 * any spot would be outside the band or within 1 MHz of 2440 MHz. */
int lorat_plan(uint32_t want_hz, uint32_t *fc_hz);
uint32_t lorat_rx_lo(void);
/* Moves the receiver this many spots (457.8 Hz) up or down, to listen to a board whose crystal is that far off. Sending isn't moved.
 * now: tune it at once, about 26 ms. Otherwise it's tuned when the radio next goes back to listening, which lorat_send does anyway.
 * lorat_plan puts it back to 0. */
int lorat_rx_move(int spots, int now);
int lorat_rx_spots(void);           /* where it is now */
/* hold: 1, or 4 in slow mode, where every pip is held four times as long.
 * Sends nsym symbols of 64 pips, the first pip starting at start_cycle (CPU cycles). Stops the receiver and sets it up
 * again. Returns 0, 1 if it started late, or negative if the radio failed. */
void lorat_tx_shift(int spots);   /* what lorat_send sends is moved by this many spots, 64 at most, until it's set again */
int lorat_send(const uint8_t (*spots)[64], int nsym, int dbm, int boost, int hold, uint32_t start_cycle, uint32_t *ended_cycle);
/* boost 0 is the maker's own setting for its tone. By the maker's table 1 to 5 add about 5.75, 7.75, 9.75, 11.75 and
 * 13.75 dB (the amplifier, then the baseband gain before it), and 6 to 10 also drive it 2 dB harder each, to 23.75 dB.
 * 11 to 14 leave the test mode alone and force the real transmitter on instead, with the gains it uses for its own packets: 11 and 12
 * Wi-Fi's strongest, driven normally and flat out, 13 and 14 the first and last of Bluetooth's, flat out.
 * It will stop getting stronger before that, once the amplifier is flat out. *sensor gets the chip's own transmit power detector, read at the end of the tone: a sum of 64 readings, only
 * good for comparing one tone with another. -1 if it couldn't be read. Returns -3 if the library's table isn't the one
 * this was worked out from: it then sends nothing. */
int lorat_tone(int spot, int dbm, uint32_t ms, int boost, int32_t *sensor);
void lorat_turnround(uint32_t *prep_us, uint32_t *restore_us, uint32_t *prep_max_us, uint32_t *restore_max_us);
int lorat_temp_x10(void);
int lorat_filter_code(void);          /* the receive filter code the library worked out for a 20 MHz channel */

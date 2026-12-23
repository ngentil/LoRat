/* Receiver: PHY calibration, LO tuning, the ADC IQ path and its settings. */
#pragma once

#include <stdint.h>

/* Settings at boot. */
#define RADIO_LO_HZ 2440000000u /* LO frequency; the stream covers LO +-40 MHz */
#define RADIO_GAIN 60           /* receive gain selector (not dB). LoRat: esp32-sdr-trx has 24 here, for its own test
                                 * bench, but its receiver runs at 60. At 24 the noise is only 2 counts: nearly deaf */

/*
 * Calibrates the PHY, tunes the RF PLL and routes baseband IQ to the sample
 * dump engine with the boot settings: 80 Msps, 40 MHz analog width, RC
 * filter code 0 and both gain stages from the gain selector. Returns one of
 * ESP_RADIO_* from control.h.
 */
unsigned radio_init(void);

/*
 * Changes one setting (op ESP_SET_*, value in its control.h encoding) with
 * the dump engine stopped, and reconfigures the receive path. Returns a
 * CTL_* status; *effective is the value now in effect.
 */
unsigned radio_set(unsigned op, uint32_t value, uint32_t *effective);

/* Settings in effect, indexed by ESP_STAT_LO_HZ..ESP_STAT_SDM_WORD; 0 otherwise. */
uint32_t radio_stat(unsigned index);

/* LoRat: the transmitter is in lorat_radio.h. */

/* The dump engine's control word for the selected sample rate (not running),
 * and the pairs it writes per 16 MHz system timer tick. */
uint32_t radio_dump_control(void);
unsigned radio_pairs_per_tick(void);

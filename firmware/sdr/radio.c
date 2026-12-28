/*
 * Receiver bring-up and settings.
 *
 * The vendor PHY library performs power-up calibration. Everything after it
 * is done here directly: the RF PLL is tuned by software, the Wi-Fi AGC is
 * disabled, the receive gain is forced, and the analog gain stages are owned
 * through the PBUS interface. No transmit path is ever enabled.
 *
 * A setting change hands the gain stages back to the hardware and repeats
 * the whole receive configuration, the sequence every setting was
 * characterised with. It runs between captures only: the ROM's analog
 * register helpers keep their state in capture bank 3, which capture.c
 * restores after every run.
 */
#include "radio.h"
#include "lo_plan.h"

#include <stdbool.h>
#include <string.h>

#include "control.h"
#include "esp_phy_init.h"
#include "esp_rom_regi2c.h"
#include "hal/clk_gate_ll.h"
#include "phy_init_data.h"
#include "platform.h"
#include "start.h" /* LoRat */
#include "soc/rtc_cntl_reg.h"
#include "soc/sens_struct.h"
#include "soc/syscon_reg.h"
#include "soc/system_reg.h"

#define PBUS_TIMEOUT_CYCLES 24000u
#define IQ_FIELDS 0x1FFF0000u  /* I/Q correction: amplitude 20:16, phase 26:21, mode 28:27 */
#define IQ_MANUAL 0x08000000u  /* bit 27 set, bit 28 clear: the fields apply */

extern int register_chipv7_phy(const esp_phy_init_data_t *init, esp_phy_calibration_data_t *cal,
                               esp_phy_calibration_mode_t mode);
extern void phy_bbpll_en_usb(bool enable);
extern void phy_init_param_set(uint8_t param);
extern unsigned rom_pbus_rd(unsigned block, unsigned index);

/* Requested settings (control.h encodings). */
static struct {
    uint32_t lo_hz;
    unsigned rate, width, filter, gain;
    unsigned rf_gain, bb_gain;  /* or ESP_AUTO */
    unsigned dc[4];             /* or ESP_DC_AUTO */
    unsigned iq;                /* amplitude | phase << 8, or ESP_AUTO */
} settings = {
    .lo_hz = RADIO_LO_HZ,
#ifdef ESPDR_NARROWBAND
    .rate = ESP_RATE_16M, .width = 20, /* the on-chip decimator needs the 16 Msps dump */
#else
    .rate = ESP_RATE_80M, .width = 40,
#endif
    .filter = 0, .gain = RADIO_GAIN,
    .rf_gain = ESP_AUTO, .bb_gain = ESP_AUTO,
    .dc = {ESP_DC_AUTO, ESP_DC_AUTO, ESP_DC_AUTO, ESP_DC_AUTO}, .iq = ESP_AUTO,
};

/* The receiver as configured. */
static struct {
    unsigned status;                /* ESP_RADIO_* */
    uint32_t lo_hz, pll_hz;         /* nominal effective LO / normal PLL coordinate */
    uint32_t sdm_word;
    enum esp32s3_lo_mode lo_mode;
    unsigned pll_cap, pll_first, pll_length;
    bool owned;                     /* gain stages held through the PBUS */
    uint32_t pbus_ctrl, pbus_mode;  /* before taking them */
    uint32_t iq_register;           /* before a manual I/Q correction */
    unsigned rf_gain, bb_gain;      /* stage words written */
    unsigned dc[4], dc_hardware[4]; /* codes in effect, and as the hardware set them */
} receiver;

/* DC offset registers 0..3 (ESP_SET_DC) as PBUS block and index. */
static const uint8_t dc_block[4] = {3, 3, 2, 2}, dc_index[4] = {1, 2, 1, 2};

/* ---- analog register access ---------------------------------------------- */

static uint8_t analog_read(uint8_t block, uint8_t reg) { return esp_rom_regi2c_read(block, 1, reg); }

static void analog_write(uint8_t block, uint8_t reg, uint8_t value)
{
    esp_rom_regi2c_write(block, 1, reg, value);
}

static void analog_write_bits(uint8_t block, uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t old = analog_read(block, reg);
    analog_write(block, reg, (uint8_t)((old & ~mask) | (value & mask)));
}

/* ---- PHY power-up and calibration ------------------------------------------ */

static void power_up_modem(void)
{
    REG(RTC_CNTL_DIG_PWC_REG) &= ~RTC_CNTL_WIFI_FORCE_PD;
    delay_us(10);
    periph_ll_wifi_bt_module_enable_clk();
    REG(SYSCON_WIFI_RST_EN_REG) |= MODEM_RESET_FIELD_WHEN_PU;
    REG(SYSCON_WIFI_RST_EN_REG) &= ~MODEM_RESET_FIELD_WHEN_PU;
    REG(RTC_CNTL_DIG_ISO_REG) &= ~RTC_CNTL_WIFI_FORCE_ISO;
    periph_ll_wifi_bt_module_disable_clk();

    /* The sample dump engine needs the Wi-Fi MAC clock (bit 6), which the
     * public clock-gate mask does not include. */
    periph_ll_enable_clk_clear_rst(PERIPH_WIFI_MODULE);
    REG(SYSTEM_WIFI_CLK_EN_REG) |= 1u << 6;
}

static bool calibrate_phy(void)
{
    periph_ll_wifi_bt_module_enable_clk();
    periph_ll_phy_calibration_module_enable_clk_clear_rst();
    periph_ll_enable_clk_clear_rst(PERIPH_RNG_MODULE);
    periph_ll_wifi_module_enable_clk_clear_rst();
    periph_ll_enable_clk_clear_rst(PERIPH_BT_MODULE);
    phy_init_param_set(1);
    phy_bbpll_en_usb(true);

    /* LoRat: in capture bank 0, which is free until the first capture. It's only used here, and it was 1.9 KB of the scarce memory. */
    esp_phy_calibration_data_t *calibration = (esp_phy_calibration_data_t *)CAPTURE_BANK_BASE;
    memset(calibration, 0, sizeof(*calibration));
    read_mac(calibration->mac);
    int result = register_chipv7_phy(&phy_init_data, calibration, PHY_RF_CAL_FULL);

    /* The PHY and RNG clocks stay on: the dump registers stop responding
     * without them. The Bluetooth clock is not needed. */
    periph_ll_disable_clk_set_rst(PERIPH_BT_MODULE);

    /* A full calibration from an empty record reports 1 (stored data
     * invalid), which the SDK also treats as success. */
    return result == 0 || result == 1;
}

/* ---- RF PLL ------------------------------------------------------------------ */

static void set_pll_capacitor(unsigned cap)
{
    analog_write(I2C_RFPLL, 1, (uint8_t)cap);
    analog_write_bits(I2C_RFPLL, 2, 0x10, (uint8_t)((cap >> 8) << 4));
}

static void set_pll_manual_capacitor(bool manual)
{
    analog_write_bits(I2C_RFPLL, 11, 0x40, manual ? 0x40 : 0);
}

/*
 * Programs the sigma-delta word, waits for the PLL's own calibration, then
 * scans all 512 VCO capacitor codes and pins the capacitor to the middle of
 * the longest run of codes the PLL reports as locked.
 */
static bool scan_pll(uint32_t lo_hz)
{
    struct esp32s3_lo_plan plan;
    if (!esp32s3_plan_lo(lo_hz, ESP32S3_LO_AUTO, &plan))
        return false;
    uint32_t word = plan.sdm_word;
    receiver.lo_hz = plan.lo_hz;
    receiver.pll_hz = plan.pll_hz;
    receiver.sdm_word = word;
    receiver.lo_mode = plan.mode;

    /* Calibrate in normal conversion, as in the external-tone tests.
     * The final receive mode is applied after configure_receiver(). */
    analog_write_bits(ESP32S3_CKGEN_BLOCK, ESP32S3_CKGEN_REG, ESP32S3_CKGEN_5_6_BIT, 0);

    REG(RFPLL_OWNER_REG) |= 1u << 25;
    set_pll_manual_capacitor(false);
    analog_write(I2C_SDM, 0, 0x07);
    analog_write(I2C_SDM, 3, (uint8_t)(word >> 16));
    analog_write(I2C_SDM, 4, (uint8_t)(word >> 8));
    analog_write(I2C_SDM, 5, (uint8_t)word);
    analog_write(I2C_SDM, 0, 0x17);

    /* Restart calibration and wait for it to report done. */
    analog_write_bits(I2C_RFPLL, 0, 0x40, 0x40);
    analog_write_bits(I2C_RFPLL, 0, 0x20, 0x00);
    analog_write_bits(I2C_RFPLL, 0, 0x20, 0x20);
    analog_write_bits(I2C_RFPLL, 0, 0x40, 0x00);
    bool calibrated = false;
    for (unsigned poll = 0; poll < 100 && !calibrated; poll++) {
        delay_us(20);
        calibrated = analog_read(I2C_RFPLL, 7) & 2;
    }
    if (!calibrated)
        return false;
    delay_us(5);

    uint8_t saved_low = analog_read(I2C_RFPLL, 1);
    uint8_t saved_high = analog_read(I2C_RFPLL, 2);
    uint8_t saved_mode = analog_read(I2C_RFPLL, 11);
    set_pll_manual_capacitor(true);
    unsigned run_start = 0, run_length = 0, best_start = 0, best_length = 0;
    for (unsigned cap = 0; cap < 512; cap++) {
        set_pll_capacitor(cap);
        delay_us(20);
        bool locked = ((analog_read(I2C_RFPLL, 12) >> 2) & 3) == 0;
        if (!locked) {
            run_length = 0;
            continue;
        }
        if (run_length++ == 0)
            run_start = cap;
        if (run_length > best_length) {
            best_start = run_start;
            best_length = run_length;
        }
    }
    analog_write(I2C_RFPLL, 1, saved_low);
    analog_write_bits(I2C_RFPLL, 2, 0x10, saved_high);
    analog_write_bits(I2C_RFPLL, 11, 0x40, saved_mode);
    if (!best_length)
        return false;

    receiver.pll_first = best_start;
    receiver.pll_length = best_length;
    receiver.pll_cap = best_start + (best_length - 1) / 2;
    set_pll_capacitor(receiver.pll_cap);
    set_pll_manual_capacitor(true);
    return true;
}

/* LoRat: the scan takes about 17 ms, and every message needs three of them: two to send and one to listen again. The answer hardly
 * changes, so it's kept for the last few frequencies. It's looked for again after a while, as it moves with the temperature, or if the
 * PLL says it isn't locked. */
#define PLL_KEEP 4
#define PLL_KEEP_TICKS (120ull * 16000000u)   /* 2 minutes */
#define PLL_SETTLE_US 300u
static struct { uint32_t lo_hz; uint16_t cap, first, length; uint64_t at; } pll_kept[PLL_KEEP];
static unsigned pll_next;
#define PLL_TRIES 5
unsigned pll_retries;                 /* since the start */

static bool tune_pll(uint32_t lo_hz)
{
    struct esp32s3_lo_plan plan;
    unsigned k = 0;
    while (k < PLL_KEEP && !(pll_kept[k].length && pll_kept[k].lo_hz == lo_hz))
        k++;
    if (k < PLL_KEEP && timer_ticks() - pll_kept[k].at < PLL_KEEP_TICKS && esp32s3_plan_lo(lo_hz, ESP32S3_LO_AUTO, &plan)) {
        analog_write_bits(ESP32S3_CKGEN_BLOCK, ESP32S3_CKGEN_REG, ESP32S3_CKGEN_5_6_BIT, 0);
        REG(RFPLL_OWNER_REG) |= 1u << 25;
        set_pll_manual_capacitor(true);
        set_pll_capacitor(pll_kept[k].cap);
        analog_write(I2C_SDM, 0, 0x07);
        analog_write(I2C_SDM, 3, (uint8_t)(plan.sdm_word >> 16));
        analog_write(I2C_SDM, 4, (uint8_t)(plan.sdm_word >> 8));
        analog_write(I2C_SDM, 5, (uint8_t)plan.sdm_word);
        analog_write(I2C_SDM, 0, 0x17);
        delay_us(PLL_SETTLE_US);
        if (((analog_read(I2C_RFPLL, 12) >> 2) & 3) == 0) {
            receiver.lo_hz = plan.lo_hz;
            receiver.pll_hz = plan.pll_hz;
            receiver.sdm_word = plan.sdm_word;
            receiver.lo_mode = plan.mode;
            receiver.pll_cap = pll_kept[k].cap;
            receiver.pll_first = pll_kept[k].first;
            receiver.pll_length = pll_kept[k].length;
            return true;
        }
    }
    /* Now and then the PLL doesn't lock on the first go, seen right after the start-up calibration. It used to leave the radio off until
     * the next restart. */
    unsigned tries = 1;
    while (!scan_pll(lo_hz)) {
        if (tries++ == PLL_TRIES)
            return false;
        pll_retries++;
        delay_us(1000);
    }
    if (k == PLL_KEEP) {
        k = pll_next;
        pll_next = (pll_next + 1) % PLL_KEEP;
    }
    pll_kept[k].lo_hz = lo_hz;
    pll_kept[k].cap = (uint16_t)receiver.pll_cap;
    pll_kept[k].first = (uint16_t)receiver.pll_first;
    pll_kept[k].length = (uint16_t)receiver.pll_length;
    pll_kept[k].at = timer_ticks();
    return true;
}

/* ---- receive path -------------------------------------------------------------- */

/* Write one analog register through the PBUS interface. */
static bool pbus_write(unsigned block, unsigned index, unsigned value)
{
    uint32_t fields = ((value & 511u) << 6) | ((block & 15u) << 2) | ((index & 3u) << 15);
    REG(PBUS_CTRL_REG) = (REG(PBUS_CTRL_REG) & 0xFFFE0001u) | (fields & 0x1FFFCu) | 2u;
    uint32_t start = cpu_cycles();
    while (REG(PBUS_STATUS_REG) & 0x80000000u) {
        if (cpu_cycles() - start > PBUS_TIMEOUT_CYCLES) {
            REG(PBUS_CTRL_REG) &= ~2u;
            return false;
        }
    }
    REG(PBUS_CTRL_REG) &= ~2u;
    return true;
}

static void set_width(unsigned mhz)
{
    bool wide = mhz == 40;
    REG(FE_WIDTH_REG) = (REG(FE_WIDTH_REG) & ~0x003F0000u) | (wide ? 0x00120000u : 0);
    REG(BB_ENABLE_REG) = (REG(BB_ENABLE_REG) & ~0xCu) | (wide ? 0x4u : 0);
}

/* Dump engine stopped, RX forces and baseband off. */
static void park_receiver(void)
{
    REG(DUMP_CTRL_REG) &= ~DUMP_CTRL_RUN;
    REG(DUMP_BANK_SELECT_REG) &= ~15u;
    REG(AGC_RX_FORCE_REG) &= ~0xC1u;
    REG(PBUS_STATUS_REG) &= ~0xCF00u;
    REG(BB_ENABLE_REG) &= ~2u;
}

/* Parks the receiver and hands the gain stages, DC offsets and I/Q
 * correction back to the hardware as configure_receiver found them. */
static bool release_receiver(void)
{
    park_receiver();
    if (!receiver.owned)
        return true;
    bool ok = true;
    for (unsigned r = 0; r < 4; r++)
        if (receiver.dc[r] != receiver.dc_hardware[r])
            ok = pbus_write(dc_block[r], dc_index[r], receiver.dc_hardware[r]) && ok;
    ok = pbus_write(0, 1, 0) && pbus_write(1, 1, 0) && pbus_write(1, 2, 0) && ok;
    REG(PBUS_CTRL_REG) = receiver.pbus_ctrl;
    REG(PBUS_MODE_REG) = receiver.pbus_mode;
    REG(IQ_CORRECTION_REG) = receiver.iq_register;
    receiver.owned = false;
    return ok;
}

static bool configure_receiver(void)
{
    park_receiver();

    /* The width selects an analog RC bank when the baseband is enabled, so
     * it is programmed before the enable edge. */
    set_width(settings.width);

    /* Enable the baseband, disable the Wi-Fi AGC and force the RX gain. */
    REG(BB_ENABLE_REG) |= 0x10000000u;
    REG(BB_ENABLE_REG) &= ~2u;
    delay_us(1);
    REG(BB_ENABLE_REG) |= 2u;
    REG(AGC_CTRL_REG) = (REG(AGC_CTRL_REG) & 0xFF00FFFFu) | 0x007F0000u;
    REG(AGC_DISABLE_REG) |= 0x80u;
    REG(AGC_RX_FORCE_REG) |= 1u;
    REG(AGC_GAIN_FORCE_REG) =
        (REG(AGC_GAIN_FORCE_REG) & 0x007FFFFFu) | (settings.gain << 24) | 0x00800000u;
    REG(PBUS_STATUS_REG) |= 0xC000u;

    /* Baseband RC filter: registers 6/7 serve 40 MHz, 4/5 serve 20 MHz. */
    set_width(settings.width);
    unsigned filter = settings.width == 40 ? 6 : 4;
    analog_write(I2C_BB_FILTER, filter, settings.filter & 63);
    analog_write(I2C_BB_FILTER, filter + 1, (settings.filter >> 8) & 63);

    /* Let the forced gain settle, capture the gain stages it selected, then
     * take PBUS ownership and hold them there with the baseband disabled. */
    delay_us(100);
    unsigned bb = (REG(PBUS_BB_GAIN_REG) >> 9) & 511;
    unsigned rf = (REG(PBUS_RF_GAIN_REG) >> 18) & 511;
    if (settings.bb_gain != ESP_AUTO)
        bb = 0x180 | settings.bb_gain;
    if (settings.rf_gain != ESP_AUTO)
        rf = settings.rf_gain;
    receiver.pbus_ctrl = REG(PBUS_CTRL_REG);
    receiver.pbus_mode = REG(PBUS_MODE_REG);
    receiver.iq_register = REG(IQ_CORRECTION_REG);
    for (unsigned r = 0; r < 4; r++)
        receiver.dc[r] = receiver.dc_hardware[r] = 0;
    REG(PBUS_MODE_REG) &= ~0x08000000u;
    REG(PBUS_CTRL_REG) |= 1u;
    receiver.owned = true;
    REG(BB_ENABLE_REG) &= ~2u;

    /* Receive-only power configuration: both TX groups stay off. */
    bool ok = pbus_write(4, 1, 0) && pbus_write(5, 1, 0) && pbus_write(0, 1, 0x184) &&
              pbus_write(1, 1, 0x189) && pbus_write(1, 2, rf) && pbus_write(0, 1, bb);
    receiver.rf_gain = rf;
    receiver.bb_gain = bb;
    for (unsigned r = 0; r < 4 && ok; r++) {
        receiver.dc[r] = receiver.dc_hardware[r] = rom_pbus_rd(dc_block[r], dc_index[r]) & 511;
        if (settings.dc[r] != ESP_DC_AUTO && settings.dc[r] != receiver.dc[r]) {
            ok = pbus_write(dc_block[r], dc_index[r], settings.dc[r]);
            receiver.dc[r] = settings.dc[r];
        }
    }
    if (settings.iq != ESP_AUTO)
        REG(IQ_CORRECTION_REG) = (receiver.iq_register & ~IQ_FIELDS) | IQ_MANUAL |
                                 ((settings.iq & 31u) << 16) | (((settings.iq >> 8) & 63u) << 21);
    if (!ok)
        return false;

    REG(DUMP_CONFIG_REG) = DUMP_CONFIG_IQ;
    delay_us(100);
    REG(DUMP_CTRL_REG) = radio_dump_control();
    REG(DUMP_BANK_SELECT_REG) = (REG(DUMP_BANK_SELECT_REG) & ~15u) | 1u;
    return true;
}

static unsigned reconfigure(bool retune)
{
    if (!release_receiver())
        return ESP_RADIO_PBUS_FAILED;
    if (retune && !tune_pll(settings.lo_hz))
        return ESP_RADIO_PLL_FAILED;
    if (!configure_receiver())
        return ESP_RADIO_PBUS_FAILED;
    /* Preserve every other CKGEN bit. On the tested PHY baseline this is
     * 0x63 -> 0x73 for 5/6, or back to 0x63 for normal conversion.
     * Reapply after every setting change, including failed-tune recovery. */
    uint8_t mode = receiver.lo_mode == ESP32S3_LO_5_6 ? ESP32S3_CKGEN_5_6_BIT : 0;
    analog_write_bits(ESP32S3_CKGEN_BLOCK, ESP32S3_CKGEN_REG, ESP32S3_CKGEN_5_6_BIT, mode);
    delay_us(3000);
    if ((analog_read(ESP32S3_CKGEN_BLOCK, ESP32S3_CKGEN_REG) & ESP32S3_CKGEN_5_6_BIT) != mode)
        return ESP_RADIO_PLL_FAILED;
    return ESP_RADIO_OK;
}

int lorat_filter_code(void);  /* LoRat: below */

unsigned radio_init(void)
{
    start_step(1); /* LoRat: how far it got, for the crash report */
    power_up_modem();
    start_step(2);
    if (!calibrate_phy())
        receiver.status = ESP_RADIO_PHY_FAILED;
    else {
        start_step(3);
        /* LoRat: the filter the calibration worked out for a 20 MHz channel. esp32-sdr-trx leaves it at 0, its widest, about 90 MHz by the
         * library's own sum, and all of that ends up in the samples. */
        unsigned filter = (unsigned)lorat_filter_code();
        if (filter >= 2 && filter <= 60)
            settings.filter = filter | filter << 8;
        receiver.status = reconfigure(true);
        start_step(4);
    }
    return receiver.status;
}

uint32_t radio_dump_control(void)
{
    return DUMP_CTRL_CIRCULAR | (settings.rate == ESP_RATE_16M ? DUMP_CTRL_16MSPS : 0);
}

unsigned radio_pairs_per_tick(void) { return settings.rate == ESP_RATE_16M ? 1 : 5; }

static bool valid_setting(unsigned op, uint32_t value)
{
    switch (op) {
    case ESP_SET_LO: return value >= ESP_LO_MIN_HZ && value <= ESP_LO_MAX_HZ;
    case ESP_SET_RATE: return value == ESP_RATE_80M || value == ESP_RATE_16M;
    case ESP_SET_WIDTH: return value == 20 || value == 40;
    case ESP_SET_FILTER: return !(value & ~0x3F3Fu);
    case ESP_SET_GAIN: return value <= 127;
    case ESP_SET_RF_GAIN: return value <= 511 || value == ESP_AUTO;
    case ESP_SET_BB_GAIN: return value <= 127 || value == ESP_AUTO;
    case ESP_SET_DC: return value >> 12 <= 3 && ((value & 0xFFF) <= 511 || (value & 0xFFF) == ESP_DC_AUTO);
    case ESP_SET_IQ: return !(value & ~0x3F1Fu) || value == ESP_AUTO;
    default: return false;
    }
}

unsigned radio_set(unsigned op, uint32_t value, uint32_t *effective)
{
    if (!valid_setting(op, value))
        return op >= ESP_SET_LO && op <= ESP_SET_IQ ? CTL_BAD_ARGUMENT : CTL_UNKNOWN_OP;
    if (receiver.status == ESP_RADIO_PHY_FAILED)
        return CTL_NOT_READY;

    typeof(settings) previous = settings;
    unsigned stat = 0;
    switch (op) {
    case ESP_SET_LO: settings.lo_hz = value; stat = ESP_STAT_LO_HZ; break;
    case ESP_SET_RATE: settings.rate = value; stat = ESP_STAT_RATE; break;
    case ESP_SET_WIDTH: settings.width = value; stat = ESP_STAT_WIDTH; break;
    case ESP_SET_FILTER: settings.filter = value; stat = ESP_STAT_FILTER; break;
    case ESP_SET_GAIN: settings.gain = value; stat = ESP_STAT_GAIN; break;
    case ESP_SET_RF_GAIN: settings.rf_gain = value; stat = ESP_STAT_RF_GAIN; break;
    case ESP_SET_BB_GAIN: settings.bb_gain = value; stat = ESP_STAT_BB_GAIN; break;
    case ESP_SET_DC: settings.dc[value >> 12] = value & 0xFFF; stat = ESP_STAT_DC0 + (value >> 12); break;
    case ESP_SET_IQ: settings.iq = value; stat = ESP_STAT_IQ; break;
    }
    /* A retune also follows a failed one, whose PLL state is unknown. */
    bool retune = settings.lo_hz != previous.lo_hz || receiver.status == ESP_RADIO_PLL_FAILED;
    receiver.status = reconfigure(retune);
    if (receiver.status != ESP_RADIO_OK) {
        settings = previous;
        receiver.status = reconfigure(true);
        return CTL_FAILED;
    }
    *effective = radio_stat(stat);
    return CTL_OK;
}

uint32_t radio_stat(unsigned index)
{
    switch (index) {
    case ESP_STAT_RADIO: return receiver.status;
    case ESP_STAT_LO_HZ: return receiver.lo_hz;
    case ESP_STAT_RATE: return settings.rate;
    case ESP_STAT_WIDTH: return settings.width;
    case ESP_STAT_FILTER: return settings.filter;
    case ESP_STAT_GAIN: return settings.gain;
    case ESP_STAT_RF_GAIN: return receiver.rf_gain;
    case ESP_STAT_BB_GAIN: return receiver.bb_gain & 127;
    case ESP_STAT_DC0:
    case ESP_STAT_DC1:
    case ESP_STAT_DC2:
    case ESP_STAT_DC3: return receiver.dc[index - ESP_STAT_DC0];
    case ESP_STAT_IQ: {
        uint32_t iq = REG(IQ_CORRECTION_REG);
        return ((iq >> 16) & 31) | (((iq >> 21) & 63) << 8);
    }
    case ESP_STAT_AUTOMATIC: {
        uint32_t automatic = (settings.rf_gain == ESP_AUTO ? 1 : 0) | (settings.bb_gain == ESP_AUTO ? 2 : 0) |
                             (settings.iq == ESP_AUTO ? 64 : 0);
        for (unsigned r = 0; r < 4; r++)
            if (settings.dc[r] == ESP_DC_AUTO)
                automatic |= 4u << r;
        return automatic;
    }
    case ESP_STAT_PLL: return receiver.pll_cap | (receiver.pll_first << 9) | (receiver.pll_length << 18);
    case ESP_STAT_LO_MODE: return receiver.lo_mode;
    case ESP_STAT_PLL_HZ: return receiver.pll_hz;
    case ESP_STAT_SDM_WORD: return receiver.sdm_word;
    default: return 0;
    }
}

/* ---- hooks required by the vendor PHY library ---------------------------------- */

uint32_t phy_enter_critical(void)
{
    uint32_t ps;
    __asm__ volatile("rsil %0, 15" : "=a"(ps)::"memory");
    return ps;
}

void phy_exit_critical(uint32_t ps) { __asm__ volatile("wsr %0, ps; rsync" ::"a"(ps) : "memory"); }

int phy_printf(const char *format, ...)
{
    (void)format;
    return 0;
}

void coex_pti_print(void) {}

int64_t esp_timer_get_time(void) { return (int64_t)(timer_ticks() / 16); }

/* ---- LoRat: the transmitter -------------------------------------------------------------------------------------------
 * Replaces esp32-sdr-trx's record player. The PHY's own test tone is keyed, and each pip moves the PLL's low byte to
 * 64 + spot, held for exactly 524288 CPU cycles (65536 / 30 MHz). See lorat_radio.h. */
#include "lorat_radio.h"

extern void txcal_debuge_mode(void);
extern void txcal_work_mode(void);
extern void start_tx_tone_step(int a, int i, int g, int b, int q, int h);
extern int txtone_linear_pwr(void);
extern uint8_t phy_param[];
extern void rom_force_txon(int on);
extern void rom_set_txclk_en(int on);
extern void rom_en_pwdet(void);
extern void ram_set_txcap_reg(const uint8_t *table, unsigned channel);

#define LORAT_STEP_MHZ 457763  /* one PLL low-byte step, in thousandths of a hertz: 30 MHz / 65536 */

static struct {
    uint32_t fc_hz, word;      /* spot 64's frequency and its PLL word (low byte 128) */
    int rx_spots;              /* where the receiver listens, in spots from there */
    int ready;
    uint32_t prep_cycles, restore_cycles, prep_max, restore_max;
    int32_t *sensor;           /* the test tone only: where to put the power detector's reading */
    int shift;                 /* spots to move what's sent by (lorat_tx_shift) */
    int steady;                /* the test tone only: play the first symbol's spots for every symbol */
} lt;

/* txcal_debuge_mode() takes the analog transmit gain for the tone from a table of 18 steps in phy_param, strongest first.
 * It uses the entry whose number is at 0x20C: 8, which is amplifier code 0x77 (119). The entries before it are what Wi-Fi
 * uses when it's louder: 4 is code 0x7F, and 3 to 0 add baseband gain. Read from libphy.a (tx_gain_set). */
#define PHY_TONE_ENTRY 0x20C
#define PHY_GAIN_CODES 14
#define PHY_TX_CAP 0x158        /* the output stage's tuning for low, middle and high channels, found by the start-up calibration */
static const uint8_t known_codes[9] = {0x7F, 0x7F, 0x7F, 0x7F, 0x7F, 0x6F, 0x5F, 0x6B, 0x77};

static bool gain_table_known(void)
{
    for (unsigned k = 0; k < 9; k++)
        if (phy_param[PHY_GAIN_CODES + k] != known_codes[k])
            return false;
    return phy_param[PHY_TONE_ENTRY] == 8;
}

/* The Wi-Fi channel, 1 to 13, nearest a frequency. */
static unsigned nearest_channel(uint32_t hz)
{
    int ch = ((int)(hz / 1000u) - 2407000 + 2500) / 5000;
    return ch < 1 ? 1 : ch > 13 ? 13 : (unsigned)ch;
}

/* The other way to get a tone out: not the calibration mode, but the transmitter as it is for a real packet, forced on. The gains
 * then come from the chip's own table for packets, which the start-up calibration filled in for full power: 0 is Wi-Fi's strongest,
 * and Bluetooth has 16 of its own after Wi-Fi's 16. The same steps as Espressif's force_txon_mode() and bt_tx_tone(). */
#define TX_GAIN_FORCE_REG 0x60006000u   /* bit 1 force, 10..17 which gain, 18..25 where the table starts */
#define TX_FORCE_REG 0x60006110u        /* 8..11 transmitter on, 12..13 as Bluetooth, 16..17 its clock */
static uint32_t packet_saved[2];
static void packet_tx(int bluetooth, unsigned entry)
{
    uint32_t g = REG(TX_GAIN_FORCE_REG);
    packet_saved[0] = g;
    packet_saved[1] = REG(TX_FORCE_REG);
    REG(TX_FORCE_REG) = (packet_saved[1] & ~0x3000u) | (bluetooth ? 0x3000u : 0);
    entry = (((g >> 18) & 0xFFu) + entry + (bluetooth ? 16u : 0u)) & 0xFFu;
    REG(TX_GAIN_FORCE_REG) = (g & ~0x0003FC00u) | (entry << 10) | 2u;
    rom_set_txclk_en(1);
    rom_force_txon(1);
    rom_en_pwdet();
    delay_us(3);
}
static void packet_tx_off(void)
{
    rom_force_txon(0);
    rom_set_txclk_en(0);
    REG(TX_GAIN_FORCE_REG) = (REG(TX_GAIN_FORCE_REG) & ~0x0003FC02u) | (packet_saved[0] & 0x0003FC02u);
    REG(TX_FORCE_REG) = packet_saved[1];
}

/* The transmit power detector. The library waits for its converter with no time limit, so try one conversion first: a hang
 * here would leave the tone on. */
static int32_t read_power_sensor(void)
{
    REG(0x6000E050u) &= ~2u;
    REG(0x6000E050u) |= 2u;
    delay_us(2);
    uint32_t t = cpu_cycles();
    while (((REG(0x6000E050u) >> 24) & 7u) != 7u)
        if (cpu_cycles() - t > 240000u)
            return -1;
    int32_t sum = 0;
    for (unsigned k = 0; k < 64; k++)
        sum += txtone_linear_pwr();
    return sum;
}

int lorat_plan(uint32_t want_hz, uint32_t *fc_hz)
{
    struct esp32s3_lo_plan plan;
    if (want_hz < LORAT_MIN_HZ || want_hz > LORAT_MAX_HZ)
        return 0;
    if (want_hz > LORAT_SPUR_HZ - LORAT_SPUR_GAP_HZ && want_hz < LORAT_SPUR_HZ + LORAT_SPUR_GAP_HZ)
        return 0;
    if (!esp32s3_plan_lo(want_hz, ESP32S3_LO_NORMAL, &plan))
        return 0;
    int low = (int)(plan.sdm_word & 0xFF);
    uint32_t fc = want_hz + (uint32_t)(((int64_t)(128 - low) * LORAT_STEP_MHZ) / 1000);
    if (!esp32s3_plan_lo(fc, ESP32S3_LO_NORMAL, &plan) || (plan.sdm_word & 0xFF) != 128)
        return 0;
    /* every spot inside the band, and clear of the spur */
    uint32_t lo = fc - 64u * LORAT_STEP_MHZ / 1000, hi = fc + 63u * LORAT_STEP_MHZ / 1000;
    if (lo < LORAT_MIN_HZ || hi > LORAT_MAX_HZ || (hi > LORAT_SPUR_HZ - LORAT_SPUR_GAP_HZ && lo < LORAT_SPUR_HZ + LORAT_SPUR_GAP_HZ))
        return 0;
    lt.fc_hz = fc;
    lt.rx_spots = 0;
    lt.word = plan.sdm_word;
    lt.ready = 1;
    *fc_hz = fc;
    return 1;
}

uint32_t lorat_rx_lo(void)
{
    return lt.fc_hz - LORAT_RX_OFFSET_HZ + (uint32_t)(int32_t)((int64_t)lt.rx_spots * LORAT_STEP_MHZ / 1000);
}

int lorat_rx_spots(void) { return lt.rx_spots; }

int lorat_rx_move(int spots, int now)
{
    if (!lt.ready || spots < -128 || spots > 128)
        return 0;
    int was = lt.rx_spots;
    lt.rx_spots = spots;
    if (!now) {
        settings.lo_hz = lorat_rx_lo();
        return 1;
    }
    uint32_t eff;
    if (radio_set(ESP_SET_LO, lorat_rx_lo(), &eff) == CTL_OK)
        return 1;
    lt.rx_spots = was;
    return 0;
}

/* Maker's scale: Espressif's tone test asks for att = asked + 40 - (signed low byte of 0x60006004), quarter dB, from 20 dBm. */
static int lorat_att(int dbm)
{
    int asked = (20 - dbm) * 4;
    int8_t trim = (int8_t)(REG(0x60006004u) & 0xFF);
    int att = asked + 40 - trim;
    return att < 0 ? 0 : att > 127 ? 127 : att;
}

/* LoRat: move everything lorat_send sends by this many spots, until it's set again. The spot is the PLL word's lowest byte, 64 to 191, so
 * there's room for 64 either way. */
void lorat_tx_shift(int spots)
{
    lt.shift = spots < -64 ? -64 : spots > 64 ? 64 : spots;
}

int lorat_send(const uint8_t (*spots)[64], int nsym, int dbm, int boost, int hold, uint32_t start_cycle, uint32_t *ended_cycle)
{
    const int packet = boost > 10;
    const uint32_t pip = LORAT_PIP_CYCLES * (uint32_t)hold;
    if (!lt.ready || nsym <= 0 || dbm < LORAT_MIN_DBM || dbm > LORAT_MAX_DBM || receiver.status != ESP_RADIO_OK ||
        boost < 0 || boost > LORAT_BOOST_MAX)
        return -1;
    bool known = gain_table_known();
    if (boost && !packet && !known)
        return -3;
    int amp = packet ? 0 : boost > 5 ? 5 : boost;
    uint32_t t = cpu_cycles();
    bool ok = release_receiver() && tune_pll(lt.fc_hz);
    if (ok && packet) {
        if (known)
            ram_set_txcap_reg(phy_param + PHY_TX_CAP, nearest_channel(lt.fc_hz));
    } else if (ok) {
        uint8_t entry = phy_param[PHY_TONE_ENTRY];
        if (amp)
            phy_param[PHY_TONE_ENTRY] = (uint8_t)(5 - amp);
        txcal_debuge_mode();  /* the PHY's own transmit test mode; it may move the PLL, so tune again */
        phy_param[PHY_TONE_ENTRY] = entry;
        /* Setting a Wi-Fi channel also tunes the output stage for it, and the library starts up on channel 11. Tune it for
         * ours, as the maker's tone test does through rftest_set_chan(). */
        if (known)
            ram_set_txcap_reg(phy_param + PHY_TX_CAP, nearest_channel(lt.fc_hz));
        ok = tune_pll(lt.fc_hz);
    }
    lt.prep_cycles = cpu_cycles() - t;
    if (lt.prep_cycles > lt.prep_max)
        lt.prep_max = lt.prep_cycles;
    int late = 0;
    if (ok) {
        uint32_t base = lt.word & ~0xFFu;
        (void)base;
        analog_write(I2C_SDM, 5, (uint8_t)(64 + lt.shift + spots[0][0]));
        if ((int32_t)(cpu_cycles() - start_cycle) > 0) {
            late = 1;
            start_cycle = cpu_cycles();
        }
        while ((int32_t)(cpu_cycles() - start_cycle) < 0) {}
        int att = lorat_att(dbm) - (packet ? (boost > 11 ? 40 : 0) : (boost - amp) * 8);     /* quarter dB: 0 is as hard as the library ever drives it */
        if (packet)
            packet_tx(boost > 12, boost == 14 ? 15 : 0);
        start_tx_tone_step(1, 0, att < 0 ? 0 : att, 0, 0, 0);
        /* each pip's start is worked out from the beginning, so rounding never adds up */
        for (int s = 0; s < nsym; s++)
            for (int k = 0; k < 64; k++) {
                uint32_t at = start_cycle + (uint32_t)(s * 64 + k) * pip;
                while ((int32_t)(cpu_cycles() - at) < 0) {}
                analog_write(I2C_SDM, 5, (uint8_t)(64 + lt.shift + (spots[lt.steady ? 0 : s][k] & 127)));
            }
        uint32_t end = start_cycle + (uint32_t)nsym * 64u * pip;
        while ((int32_t)(cpu_cycles() - end) < 0) {}
        if (lt.sensor)
            *lt.sensor = read_power_sensor();
        start_tx_tone_step(0, 0, 0, 0, 0, 0);
        if (packet)
            packet_tx_off();
        analog_write(I2C_SDM, 5, 128);
        *ended_cycle = end;
    }
    t = cpu_cycles();
    txcal_work_mode();
    receiver.status = reconfigure(true);
    lt.restore_cycles = cpu_cycles() - t;
    if (lt.restore_cycles > lt.restore_max)
        lt.restore_max = lt.restore_cycles;
    if (!ok || receiver.status != ESP_RADIO_OK)
        return -2;
    return late;
}

/* A plain tone on one spot for ms milliseconds (at most LORAT_TONE_MS), for the loudness test and bench checks. */
int lorat_tone(int spot, int dbm, uint32_t ms, int boost, int32_t *sensor)
{
    *sensor = -1;
    if (ms > LORAT_TONE_MS)
        ms = LORAT_TONE_MS;
    static uint8_t one[1][64];
    for (int k = 0; k < 64; k++)
        one[0][k] = (uint8_t)spot;
    int left = (int)(ms * 240000u / (64u * LORAT_PIP_CYCLES));
    if (left < 1)
        left = 1;
    uint32_t end;
    lt.sensor = sensor;
    lt.steady = 1;
    int r = lorat_send(one, left, dbm, boost, 1, cpu_cycles() + 2400000u, &end);   /* whole symbols of one spot */
    lt.sensor = 0;
    lt.steady = 0;
    return r;
}

/* LoRat: the start-up calibration (rc_cal) leaves the filter's codes at 0x167. A code of c passes about (code + 8) * 19 / (c + 8) MHz,
 * as phy_rx_band_set() works it out. Read from libphy.a. */
int lorat_filter_code(void) { return phy_param[0x167]; }

void lorat_turnround(uint32_t *prep_us, uint32_t *restore_us, uint32_t *prep_max_us, uint32_t *restore_max_us)
{
    *prep_us = lt.prep_cycles / 240;
    *restore_us = lt.restore_cycles / 240;
    *prep_max_us = lt.prep_max / 240;
    *restore_max_us = lt.restore_max / 240;
}

/* The chip's temperature sensor (part of the SAR ADC on the S3), driven as the SDK's sar_periph_ctrl does, range 2
 * (-10 to 80 C). Degrees x10, without the chip's own calibration (about 1 C out). */
int lorat_temp_x10(void)
{
    REG(0x6000E044u) &= ~(1u << 18);                            /* ANA_CONFIG_REG, I2C_SAR_M: the I2C bus to the SAR block on */
    REG(0x6000E048u) |= (1u << 16);                             /* ANA_CONFIG2_REG, ANA_SAR_CFG2_M */
    REG(SYSTEM_PERIP_CLK_EN0_REG) |= SYSTEM_APB_SARADC_CLK_EN;
    SENS.sar_peri_clk_gate_conf.tsens_clk_en = 1;
    SENS.sar_tctrl.tsens_power_up_force = 1;
    SENS.sar_tctrl2.tsens_xpd_force = 1;
    SENS.sar_tctrl.tsens_power_up = 1;
    analog_write_bits(0x69, 6, 0x0F, 15);                       /* I2C_SARADC_TSENS_DAC: range 2 */
    delay_us(400);
    uint32_t sum = 0;
    for (unsigned k = 0; k < 16; k++) {
        REG(0x60008850u) |= 1u << 24;                           /* tsens_dump_out */
        uint32_t t = cpu_cycles();
        while (!(REG(0x60008850u) & (1u << 8)) && cpu_cycles() - t < 240000u)       /* tsens_ready */
            ;
        REG(0x60008850u) &= ~(1u << 24);
        sum += REG(0x60008850u) & 0xFFu;                        /* tsens_out */
        delay_us(50);
    }
    /* IDF: 0.4386 x raw - 20.52 for this range */
    return (int)((int64_t)sum * 4386 / 16 / 1000) - 205;
}

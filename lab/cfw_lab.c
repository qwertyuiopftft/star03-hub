/*
 * Star03-OSU-CFW v0.4-LAB — Live Hardware Telemetry, Oscillogram & Parameter Sweep Engine
 * Target: XP-Pen Star 03 (28BD:0907) — PIC32MX230F128H (rev A2, 64-pin, 128K Flash, 16K SRAM, 60 MHz)
 * Base firmware: UG901_BPU1006_V11 (2023-02-21)
 *
 * Zero flash/EEPROM writes! All lab parameters live in volatile SRAM (0xA0001C00) and default
 * on boot to the proven p1 v0.3.2 RAW baseline (5x5, adc=16, coil=18, settle=6us, agc_cap=30, adcs=1).
 *
 * HID OUT commands on Interface 02 (EP03 OUT, 10 bytes, Report ID 0x02, Magic 0xE0):
 *   02 E0 01 <agc_cap> <adcs> <tsamp> <coil_ticks> <adc_samples> <settle_x10> <flags>
 *   02 E0 02 <page>         -> replies 02 E1 <page> <7 bytes telemetry> on EP83 IN
 *   02 E0 03                -> reset max/clip/frame_us_max stats
 *   02 E0 04 <axis>         -> arm 32-sample raw oscillogram capture (0=X center coil, 1=Y center coil)
 *   02 E0 05                -> ping (replies 02 E1 FF 'L' 'A' 'B' '0' '4' 0 0)
 *   02 E0 06 <press_div>    -> set pressure decimator (1..255; 255 = no-pressure lock)
 */
#include <stdint.h>

#define LAB_MAGIC 0x4C414234u  /* "LAB4" */

#define FLAG_AUTO_ADC    (1u << 0)  /* PIC32MX hardware auto-convert SSRC=7, ASAM=1, CLRASAM=1 */
#define FLAG_SWEEP_HOLD  (1u << 1)  /* Hold previous XY across pressure-sweep frames */
#define FLAG_DISCARD_2   (1u << 2)  /* Drop first 2 ADC samples (highest ringing) */
#define FLAG_NORM_16     (1u << 3)  /* Normalize adc_sum back to 16-sample scale */
#define FLAG_INTERP_LOG3 (1u << 4)  /* 0x10: 3-pt log2 | 0x20: pos2 only | 0x30: pos1 only | 0x00: avg(pos1,pos2) */
#define FLAG_INTERP_POS2 (1u << 5)
#define FLAG_NO_PRESSURE (1u << 6)  /* No-pressure lock (only peak-drop auto-retune) */
#define FLAG_SKIP_MODE2  (1u << 7)  /* Skip mode==2 Express-Key pass while pen tracked */

/* -------- PIC32MX230F128H Hardware SFRs (verified via p32mx230f128h.h) -------- */
#define SFR_U32(addr)  (*(volatile uint32_t *)(addr))

#define REG_TMR4       SFR_U32(0xBF800C10u)
#define REG_AD1CON1    SFR_U32(0xBF809000u)
#define REG_AD1CON1CLR SFR_U32(0xBF809004u)
#define REG_AD1CON1SET SFR_U32(0xBF809008u)
#define REG_AD1CON2    SFR_U32(0xBF809010u)
#define REG_AD1CON3    SFR_U32(0xBF809020u)
#define REG_AD1CHS     SFR_U32(0xBF809040u)
#define REG_AD1CSSL    SFR_U32(0xBF809050u)
#define REG_ADC1BUF0   SFR_U32(0xBF809070u)
#define ADC1BUF_AT(i)  SFR_U32(0xBF809070u + ((uint32_t)(i) << 4))

#define REG_IFS0       SFR_U32(0xBF881030u)
#define REG_IFS0CLR    SFR_U32(0xBF881034u)
#define REG_LATBCLR    SFR_U32(0xBF886134u)
#define REG_LATBSET    SFR_U32(0xBF886138u)
#define REG_LATFCLR    SFR_U32(0xBF886534u)
#define REG_LATFSET    SFR_U32(0xBF886538u)

/* -------- Stock Firmware KSEG1 SRAM Addresses ($gp = 0xA0007FF0) -------- */
#define MEM_U8(addr)   (*(volatile uint8_t  *)(addr))
#define MEM_U32(addr)  (*(volatile uint32_t *)(addr))

#define VAR_EP83_CMD_BD   MEM_U32(0xA00000BCu)
#define VAR_COIL_TICKS    MEM_U32(0xA00001F8u)
#define VAR_LUT_X_COPY    MEM_U32(0xA0000200u)
#define VAR_HOVER_FRZ_X   MEM_U8(0xA000024Au)
#define VAR_PR2_CUR       MEM_U8(0xA000025Cu)
#define VAR_AGC_CUR       MEM_U32(0xA000028Cu)
#define VAR_SCAN_MODE     MEM_U8(0xA00002E7u)
#define VAR_STAGE1_N      MEM_U32(0xA0000304u)
#define VAR_RAW_X_COPY    MEM_U32(0xA00003ACu)
#define VAR_SCAN_IDX      MEM_U8(0xA00003D9u)
#define VAR_ADC_SUM       MEM_U32(0xA000043Cu)
#define VAR_ADC_CNT       MEM_U32(0xA0000448u)
#define VAR_LAST_SAMPLE   MEM_U32(0xA0000494u)
#define VAR_LAST_ADC      MEM_U32(0xA00004D4u)
#define VAR_AGC_X         MEM_U32(0xA00004E4u)
#define VAR_LUT_Y_OUT     MEM_U32(0xA00004F8u)
#define VAR_LUT_Y_FLAG    MEM_U8(0xA0000504u)
#define VAR_PEN_FOUND     MEM_U32(0xA000051Cu)
#define VAR_COIL_X_ID     MEM_U8(0xA0000538u)
#define VAR_HOVER_FRZ_Y   MEM_U8(0xA0000580u)
#define VAR_LUT_X_FLAG    MEM_U8(0xA0000588u)
#define VAR_COIL_Y_ID     MEM_U8(0xA000059Cu)
#define VAR_RAW_Y_COPY    MEM_U32(0xA00005B0u)
#define VAR_LUT_X_OUT     MEM_U32(0xA00005DCu)
#define VAR_SCAN_STATE    MEM_U8(0xA00005E0u)
#define VAR_SCAN_BUSY     MEM_U8(0xA0000605u)
#define VAR_LUT_Y_COPY    MEM_U32(0xA0000630u)
#define VAR_LAST_PEAK_IDX MEM_U8(0xA000063Bu)
#define VAR_AGC_Y         MEM_U32(0xA0000654u)
#define VAR_EP83_TX_BD    MEM_U32(0xA0000678u)
#define VAR_EKEY_DIV      MEM_U8(0xA00006B3u)

#define VAR_CALC_X_OUT    MEM_U32(0xA00008F4u)
#define VAR_CALC_Y_OUT    MEM_U32(0xA00008F8u)
#define VAR_STG1_OUT_X    MEM_U32(0xA0000AE4u)
#define VAR_STG1_OUT_Y    MEM_U32(0xA0000AE8u)
#define VAR_PEN_LIFT_MARK MEM_U32(0xA0000AF0u)
#define VAR_STG1_SUM_X    MEM_U32(0xA0000AF8u)
#define VAR_STG1_SUM_Y    MEM_U32(0xA0000AFCu)
#define VAR_STG1_CNT      MEM_U8(0xA0000B0Cu)

#define USB_OUT_BUF       ((volatile uint8_t *)0xA0000EB4u)
#define USB_IN_BUF        ((volatile uint8_t *)0xA0001120u)

#define LUT_X_PTR         ((const uint32_t *)0xA0001190u)
#define LUT_Y_PTR         ((const uint32_t *)0xA00013B0u)

typedef struct {
    uint8_t  idx;
    uint8_t  coil;
    uint16_t pad;
    uint32_t adc_sum;
    uint32_t last_adc;
} CoilSample;

typedef struct {
    CoilSample raw[7];
    CoilSample sorted[7];
} CoilBlock;

#define COIL_BLK_X ((volatile CoilBlock *)0xA0000B88u)
#define COIL_BLK_Y ((volatile CoilBlock *)0xA0000C80u)

/* Volatile lab state in verified free SRAM (0xA0001C00..~0xA0001D00, well within 16 KiB!) */
typedef struct {
    uint32_t magic;
    /* Live configurable parameters */
    uint8_t  agc_cap;       /* 0..30 (bit 7 = fixed N instead of cap) */
    uint8_t  adcs;          /* 0..4 */
    uint8_t  tsamp;         /* manual TMR4 ticks (1..32) or auto SAMC (1..31) */
    uint8_t  coil_ticks;    /* 8..28 */
    uint8_t  adc_samples;   /* 8..32 */
    uint8_t  settle_x10;    /* settle_ticks = settle_x10 * 10 (36 => 360 = 6.0 us) */
    uint8_t  flags;         /* FLAG_* bitmask */
    uint8_t  press_div;     /* 1..255 (255 = no-pressure lock) */
    uint8_t  precharge_x10; /* integrator charge wait AFTER RF1=0 (ticks = precharge_x10 * 15, i.e. 0.25us/unit! 64 => 16us) */
    uint8_t  pad_r2[2];
    uint32_t hw_adc_key;    /* Cached applied ADC SFR config key */

    /* Scheduler / filter state */
    uint32_t xy_since_press;
    uint32_t total_xy_frames;
    uint32_t total_press_sweeps;
    uint32_t prev_raw_x;
    uint32_t prev_raw_y;
    uint32_t hold_x;
    uint32_t hold_y;
    uint8_t  is_moving;
    uint8_t  move_hold;
    uint8_t  was_sweep;
    uint8_t  telem_pending;
    uint8_t  telem_page;
    uint8_t  osc_arm;
    uint8_t  osc_axis;
    uint8_t  osc_done;

    /* Live telemetry stats */
    uint16_t max_sample_x;
    uint16_t max_sample_y;
    uint16_t clip_samples;
    uint16_t frame_us_last;
    uint16_t frame_us_max;
    uint16_t scan_us_last;
    uint32_t last_frame_cp0;
    uint32_t scan_cycles_acc;

    /* Coherent snapshot of last XY frame coils */
    uint16_t snap_x[5];
    uint16_t snap_y[5];
    uint16_t peak_sum_x;
    uint16_t peak_sum_y;
    uint8_t  peak_idx_x;
    uint8_t  peak_idx_y;
    uint8_t  osc_agc;
    uint8_t  osc_pr2;
    uint8_t  osc_coil_id;
    uint8_t  osc_settle_x10;
    uint8_t  osc_adcs;
    uint8_t  osc_tsamp;
    uint16_t osc_buf[32];
} CfwLabState;

#define LAB_STATE ((volatile CfwLabState *)0xA0001C00u)

__attribute__((used))
const char cfw_banner[] = "STAR03-OSU-CFW-v0.4-LAB2:probe";

static inline uint32_t read_cp0_count(void) {
    uint32_t v;
    __asm__ volatile ("mfc0 %0, $9, 0" : "=r"(v));
    return v;
}

static __attribute__((noinline)) volatile CfwLabState *lab_get_state(void) {
    volatile CfwLabState *st = LAB_STATE;
    if (st->magic != LAB_MAGIC) {
        volatile uint32_t *p = (volatile uint32_t *)st;
        for (uint32_t i = 0u; i < (sizeof(CfwLabState) / 4u); i++) p[i] = 0u;
        st->agc_cap        = 30u;
        st->adcs           = 1u;
        st->tsamp          = 2u;
        st->coil_ticks     = 18u;
        st->adc_samples    = 16u;
        st->settle_x10     = 36u;   /* 360 ticks = 6.0 us */
        st->press_div      = 28u;
        st->hw_adc_key     = 0x00010710u; /* manual, adcs=1, samc=7, n=16 (stock boot state) */
        st->magic          = LAB_MAGIC;
    }
    return st;
}

static __attribute__((noinline)) void wait_tmr4(uint32_t ticks) {
    REG_TMR4 = 0u;
    REG_IFS0CLR = (1u << 19);
    uint32_t guard = ticks + 200u;
    while (REG_TMR4 < ticks && --guard) {}
}

static void sync_adc_hw(volatile CfwLabState *st, uint32_t tracking) {
    uint32_t want_auto = (tracking && (st->flags & FLAG_AUTO_ADC)) ? 1u : 0u;
    uint32_t want_adcs = tracking ? (uint32_t)st->adcs : 1u;
    uint32_t want_samc = 7u;
    if (want_auto) {
        want_samc = (uint32_t)st->tsamp;
        if (want_samc < 1u) want_samc = 1u;
        if (want_samc > 31u) want_samc = 31u;
    }
    uint32_t n = tracking ? (uint32_t)st->adc_samples : 16u;
    uint32_t burst_n = (n > 16u) ? 16u : n;
    if (burst_n < 1u) burst_n = 1u;

    uint32_t key = (want_auto << 24) | (want_adcs << 16) | (want_samc << 8) | burst_n;
    if (key == st->hw_adc_key) return;

    REG_AD1CON1 = 0u;
    __asm__ volatile ("nop; nop; nop; nop");
    REG_AD1CHS  = 0x00170000u;
    REG_AD1CSSL = 0u;
    REG_AD1CON3 = (want_samc << 8) | want_adcs;
    if (want_auto) {
        REG_AD1CON2 = ((burst_n - 1u) & 0xFu) << 2;
        REG_IFS0CLR = (1u << 28);
        REG_AD1CON1 = 0xA0F0u; /* ON=1, SIDL=1, SSRC=7, CLRASAM=1, ASAM=0 */
    } else {
        REG_AD1CON2 = 0u;
        REG_AD1CON1 = 0xA000u; /* ON=1, SIDL=1, manual SAMP */
    }
    wait_tmr4(120u); /* 2.0 us ADC wake-up settle */
    st->hw_adc_key = key;
}

static inline uint32_t manual_adc_sample(uint32_t tsamp_ticks) {
    REG_AD1CON1SET = 0x0002u; /* SAMP = 1 */
    wait_tmr4(tsamp_ticks);
    REG_AD1CON1CLR = 0x0002u; /* SAMP = 0 -> start 12-TAD conversion */
    uint32_t guard = 600u;
    while (!(REG_AD1CON1 & 1u) && --guard) {}
    return REG_ADC1BUF0;
}

/* =========================================================================
 * 1. cfw_lab_settle_and_adc — Hooked into Timer2ISR @ 0x9D007AD8
 * ========================================================================= */
void cfw_lab_settle_and_adc(void) {
    volatile CfwLabState *st = lab_get_state();
    uint32_t t0 = read_cp0_count();
    uint32_t tracking = (VAR_PEN_FOUND >= 4u) ? 1u : 0u;

    /* Stock 0x9D01AAD4: RB4 low (begin settle/blanking window) */
    REG_LATBCLR = 0x10u;
    uint32_t settle = tracking ? ((uint32_t)st->settle_x10 * 10u) : 360u;
    if (settle < 20u) settle = 20u;
    wait_tmr4(settle);

    /* Dynamic / capped / fixed AGC blanking */
    uint32_t agc_used = 0u;
    if (tracking) {
        if (st->agc_cap & 0x80u) {
            agc_used = (uint32_t)(st->agc_cap & 0x7Fu);
        } else {
            agc_used = VAR_AGC_CUR;
            if (agc_used > (uint32_t)st->agc_cap) agc_used = (uint32_t)st->agc_cap;
        }
        for (uint32_t k = 0u; k < agc_used; k++) {
            wait_tmr4(0x73u); /* 115 ticks = 1.917 us */
        }
    }

    /* Stock 0x9D01AB50: RF1 low (release integrator reset -> starts charging!) */
    REG_LATFCLR = 0x02u;

    /* LAB2 Integrator Pre-Charge Window: let integrator ramp to high-SNR plateau before ADC burst */
    if (tracking && st->precharge_x10 > 0u) {
        wait_tmr4((uint32_t)st->precharge_x10 * 15u); /* 15 ticks @ 60MHz = 0.25 us per unit */
    }

    /* Ensure ADC SFRs match active lab configuration */
    sync_adc_hw(st, tracking);

    uint32_t n_samp = tracking ? (uint32_t)st->adc_samples : 16u;
    if (n_samp < 4u) n_samp = 4u;
    if (n_samp > 32u) n_samp = 32u;
    uint32_t tsamp_ticks = tracking ? (uint32_t)st->tsamp : 2u;
    if (tsamp_ticks < 1u) tsamp_ticks = 1u;

    uint32_t sum = 0u;
    uint32_t used = 0u;
    uint32_t last = 0u;
    uint32_t local_max = 0u;
    uint32_t discard2 = (tracking && (st->flags & FLAG_DISCARD_2) && n_samp > 4u) ? 1u : 0u;

    /* One-shot 32-sample raw oscillogram capture on requested center coil! */
    uint32_t want_osc = 0u;
    if (tracking && st->osc_arm == 1u && VAR_SCAN_MODE == 1u && VAR_SCAN_IDX == 2u) {
        if ((st->osc_axis == 0u && VAR_SCAN_STATE == 2u) ||
            (st->osc_axis == 1u && VAR_SCAN_STATE == 5u)) {
            want_osc = 1u;
        }
    }

    if (want_osc) {
        if (st->flags & FLAG_AUTO_ADC) {
            REG_AD1CON1 = 0u;
            __asm__ volatile ("nop; nop; nop; nop");
            REG_AD1CON2 = 0u;
            REG_AD1CON3 = (7u << 8) | (uint32_t)st->adcs;
            REG_AD1CON1 = 0xA000u;
            st->hw_adc_key = 0u;
        }
        for (uint32_t i = 0u; i < 32u; i++) {
            uint32_t s = manual_adc_sample(tsamp_ticks);
            st->osc_buf[i] = (uint16_t)s;
            if (i < n_samp) {
                if (s >= 1020u) st->clip_samples++;
                if (s > local_max) local_max = s;
                if (!(discard2 && i < 2u)) { sum += s; used++; }
                last = s;
            }
        }
        st->osc_agc        = (uint8_t)agc_used;
        st->osc_pr2        = VAR_PR2_CUR;
        st->osc_coil_id    = (st->osc_axis == 0u) ? VAR_COIL_X_ID : VAR_COIL_Y_ID;
        st->osc_settle_x10 = st->settle_x10;
        st->osc_adcs       = st->adcs;
        st->osc_tsamp      = st->tsamp;
        st->osc_arm        = 0u;
        st->osc_done       = 1u;
    } else if (tracking && (st->flags & FLAG_AUTO_ADC)) {
        uint32_t done_cnt = 0u;
        while (done_cnt < n_samp) {
            uint32_t take = n_samp - done_cnt;
            uint32_t bsz = (n_samp > 16u) ? 16u : n_samp;
            if (take > bsz) take = bsz;
            REG_IFS0CLR = (1u << 28);
            REG_AD1CON1SET = 0x0004u; /* ASAM = 1 */
            uint32_t guard = 3000u;
            while (!(REG_IFS0 & (1u << 28)) && --guard) {}
            REG_AD1CON1CLR = 0x0004u;
            for (uint32_t j = 0u; j < take; j++) {
                uint32_t s = ADC1BUF_AT(j);
                uint32_t idx = done_cnt + j;
                if (s >= 1020u) st->clip_samples++;
                if (s > local_max) local_max = s;
                if (!(discard2 && idx < 2u)) { sum += s; used++; }
                last = s;
            }
            done_cnt += take;
        }
    } else {
        for (uint32_t i = 0u; i < n_samp; i++) {
            uint32_t s = manual_adc_sample(tsamp_ticks);
            if (tracking && s >= 1020u) st->clip_samples++;
            if (s > local_max) local_max = s;
            if (!(discard2 && i < 2u)) { sum += s; used++; }
            last = s;
        }
    }

    if (tracking) {
        if (VAR_SCAN_STATE == 2u && local_max > st->max_sample_x) st->max_sample_x = (uint16_t)local_max;
        if (VAR_SCAN_STATE == 5u && local_max > st->max_sample_y) st->max_sample_y = (uint16_t)local_max;
        if ((st->flags & FLAG_NORM_16) && used != 16u && used > 0u) {
            sum = (sum * 16u + (used >> 1)) / used;
        }
    }

    VAR_LAST_SAMPLE = last;
    VAR_ADC_SUM     = sum;
    VAR_ADC_CNT     = n_samp;
    VAR_LAST_ADC    = last;

    /* Stock 0x9D01AB5C: RF1 high, RB4 high */
    REG_LATFSET = 0x02u;
    REG_LATBSET = 0x10u;

    if (tracking) {
        st->scan_cycles_acc += (read_cp0_count() - t0);
    }
}

/* =========================================================================
 * 2. cfw_lab_coil_ticks — Dynamic coil_ticks loader @ 0x9D011888 & 0x9D011B44
 * ========================================================================= */
void cfw_lab_coil_ticks(void) {
    volatile CfwLabState *st = lab_get_state();
    uint32_t ct = (uint32_t)st->coil_ticks;
    if (ct < 8u) ct = 8u;
    if (ct > 36u) ct = 36u;
    VAR_COIL_TICKS = ct;
}

/* =========================================================================
 * 3. cfw_sort_coils (5x5 clean sort, zeroes slots 5..6)
 * ========================================================================= */
static void sort_one_block(volatile CoilBlock *blk) {
    for (int i = 5; i < 7; i++) {
        blk->raw[i].idx = (uint8_t)i;
        blk->raw[i].coil = 0u;
        blk->raw[i].pad = 0u;
        blk->raw[i].adc_sum = 0u;
        blk->raw[i].last_adc = 0u;
    }
    for (int i = 0; i < 7; i++) blk->sorted[i] = blk->raw[i];
    for (int i = 1; i < 5; i++) {
        CoilSample key = blk->sorted[i];
        int j = i - 1;
        while (j >= 0 && blk->sorted[j].adc_sum < key.adc_sum) {
            blk->sorted[j + 1] = blk->sorted[j];
            j--;
        }
        blk->sorted[j + 1] = key;
    }
}

void cfw_sort_coils(void) {
    sort_one_block(COIL_BLK_X);
    sort_one_block(COIL_BLK_Y);
}

/* =========================================================================
 * 4. Sub-coil Math (supports live A/B: avg(pos1,pos2), log3, pos2, pos1)
 * ========================================================================= */
static uint32_t isqrt32(uint32_t n) {
    uint32_t res = 0u;
    uint32_t bit = 1u << 30;
    while (bit > n) bit >>= 2;
    while (bit != 0u) {
        uint32_t t = res + bit;
        if (n >= t) { n -= t; res = (res >> 1) + bit; }
        else { res >>= 1; }
        bit >>= 2;
    }
    return res;
}

static int32_t sqrt_q4(uint32_t v) {
    if (v == 0u) return 0;
    if (v < (1u << 24)) return (int32_t)isqrt32(v << 8);
    return (int32_t)(isqrt32(v) << 4);
}

static const uint16_t LOG2_Q15_LUT[65] = {
        0,   733,  1455,  2166,  2866,  3556,  4236,  4907,
     5568,  6220,  6863,  7498,  8124,  8742,  9352,  9954,
    10549, 11136, 11716, 12289, 12855, 13415, 13968, 14514,
    15055, 15589, 16117, 16639, 17156, 17667, 18173, 18673,
    19168, 19658, 20143, 20623, 21098, 21568, 22034, 22495,
    22952, 23404, 23852, 24296, 24736, 25172, 25604, 26031,
    26455, 26876, 27292, 27705, 28114, 28520, 28922, 29321,
    29717, 30109, 30498, 30884, 31267, 31647, 32024, 32397,
    32768
};

static int32_t log2_q15(uint32_t v) {
    if (v <= 1u) return 0;
    uint32_t lz = (uint32_t)__builtin_clz(v);
    uint32_t exp = 31u - lz;
    uint32_t norm = v << lz;
    uint32_t idx  = (norm >> 25) & 0x3Fu;
    uint32_t frac = (norm >> 17) & 0xFFu;
    uint32_t y0 = LOG2_Q15_LUT[idx];
    uint32_t y1 = LOG2_Q15_LUT[idx + 1u];
    return (int32_t)((exp << 15) + y0 + (((y1 - y0) * frac) >> 8));
}

static inline uint32_t get_safe_adc(volatile CoilBlock *blk, int idx) {
    if (idx < 0 || idx >= 5) return 0u;
    return blk->raw[idx].adc_sum;
}

static inline int32_t clamp_i32(int32_t x, int32_t lo, int32_t hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static uint32_t calc_axis_lab(volatile CoilBlock *blk, uint8_t max_coil, int32_t max_edge_x) {
    volatile CfwLabState *st = lab_get_state();
    int s0 = (int)blk->sorted[0].idx;
    if (s0 < 0 || s0 >= 5) s0 = 0;
    VAR_LAST_PEAK_IDX = (uint8_t)s0;

    uint8_t cid = blk->raw[s0].coil;
    int32_t base = (int32_t)cid * 1280;
    uint32_t vc = get_safe_adc(blk, s0);
    int32_t c = sqrt_q4(vc);

    if (s0 == 0 && c > 0) {
        int32_t d = sqrt_q4(get_safe_adc(blk, 1));
        return (uint32_t)clamp_i32(base + clamp_i32((640 * d) / c, 0, 640), 0, max_edge_x);
    }
    if (s0 == 4 && c > 0) {
        int32_t b = sqrt_q4(get_safe_adc(blk, 3));
        return (uint32_t)clamp_i32(base - clamp_i32((640 * b) / c, 0, 640), 0, max_edge_x);
    }

    uint32_t vb = get_safe_adc(blk, s0 - 1);
    uint32_t vd = get_safe_adc(blk, s0 + 1);
    int32_t b = sqrt_q4(vb);
    int32_t d = sqrt_q4(vd);

    if (cid == 1u) {
        return (c > 0) ? (uint32_t)clamp_i32((d * 1920) / c, 0, max_edge_x) : (uint32_t)base;
    }
    if (cid == max_coil) {
        return (c > 0) ? (uint32_t)clamp_i32(max_edge_x - (b * 1920) / c, 0, max_edge_x) : (uint32_t)base;
    }

    uint32_t mode = (st->flags >> 4) & 3u;
    if (mode == 1u) {
        int32_t lb = log2_q15(vb);
        int32_t lc = log2_q15(vc);
        int32_t ld = log2_q15(vd);
        int32_t den = (2 * lc) - lb - ld;
        if (den <= 16) return (uint32_t)base;
        return (uint32_t)clamp_i32(base + clamp_i32(((ld - lb) * 640) / den, -640, 640), 0, max_edge_x);
    }

    int32_t pos2 = base;
    int32_t den2 = (2 * c) - b - d;
    if (den2 > 0) {
        pos2 = base + clamp_i32(((d - b) * 640) / den2, -640, 640);
    }
    if (mode == 2u) {
        return (uint32_t)clamp_i32(pos2, 0, max_edge_x);
    }

    int has_4pt = (b <= d) ? (s0 + 2 < 5) : (s0 - 2 >= 0);
    if (!has_4pt) {
        return (uint32_t)clamp_i32(pos2, 0, max_edge_x);
    }
    int32_t a = sqrt_q4(get_safe_adc(blk, s0 - 2));
    int32_t e = sqrt_q4(get_safe_adc(blk, s0 + 2));
    int32_t pos1 = pos2;
    int32_t den1 = (b <= d) ? ((b - c) - d + e) : ((a - b) - c + d);
    if (den1 < -4 || den1 > 4) {
        pos1 = base + clamp_i32(((b - d) * 1280) / den1, -640, 640);
    }
    if (mode == 3u) {
        return (uint32_t)clamp_i32(pos1, 0, max_edge_x);
    }
    return (uint32_t)clamp_i32((pos1 + pos2) >> 1, 0, max_edge_x);
}

uint32_t cfw_calc_x(void) { return calc_axis_lab(COIL_BLK_X, 42u, 55040); }
uint32_t cfw_calc_y(void) { return calc_axis_lab(COIL_BLK_Y, 26u, 34560); }

/* =========================================================================
 * 5. O(log N) Bit-Exact Factory Linearity LUT
 * ========================================================================= */
static uint32_t lut_lookup_exact(uint32_t raw, const uint32_t *lut, uint32_t count,
                                 uint32_t prev_out, uint8_t *cleared_flag) {
    uint32_t first = lut[0];
    if (raw < first) return first;
    uint32_t last = lut[count - 1u];
    if (raw > last) return last + first;
    *cleared_flag = 0u;
    if (raw == first) return prev_out;
    uint32_t lo = 0u, hi = count - 2u;
    while (lo < hi) {
        uint32_t mid = (lo + hi + 1u) >> 1;
        if (lut[mid] < raw) lo = mid;
        else hi = mid - 1u;
    }
    uint32_t x0 = lut[lo], x1 = lut[lo + 1u];
    if (x1 <= x0) return prev_out;
    return first + lo * 400u + ((raw - x0) * 400u) / (x1 - x0);
}

void cfw_lut_x(void) {
    uint32_t raw = VAR_CALC_X_OUT;
    VAR_RAW_X_COPY = raw;
    uint8_t dummy = 1u;
    uint32_t out = lut_lookup_exact(raw, LUT_X_PTR, 136u, VAR_LUT_X_OUT, &dummy);
    if (dummy == 0u) VAR_LUT_X_FLAG = 0u;
    VAR_LUT_X_OUT  = out;
    VAR_LUT_X_COPY = out;
}

void cfw_lut_y(void) {
    uint32_t raw = VAR_CALC_Y_OUT;
    VAR_RAW_Y_COPY = raw;
    uint8_t dummy = 1u;
    uint32_t out = lut_lookup_exact(raw, LUT_Y_PTR, 85u, VAR_LUT_Y_OUT, &dummy);
    if (dummy == 0u) VAR_LUT_Y_FLAG = 0u;
    VAR_LUT_Y_OUT  = out;
    VAR_LUT_Y_COPY = out;
}

/* =========================================================================
 * 6. cfw_stage1_filter — Pure RAW + optional FLAG_SWEEP_HOLD
 * ========================================================================= */
static inline int32_t iabs32(int32_t x) { return (x < 0) ? -x : x; }

void cfw_stage1_filter(void) {
    uint32_t raw_x = VAR_LUT_X_OUT;
    uint32_t raw_y = VAR_LUT_Y_OUT;
    volatile CfwLabState *st = lab_get_state();

    VAR_STAGE1_N    = 1u;
    VAR_HOVER_FRZ_X = 0u;
    VAR_HOVER_FRZ_Y = 0u;
    VAR_STG1_SUM_X  = 0u;
    VAR_STG1_SUM_Y  = 0u;
    VAR_STG1_CNT    = 0u;

    if (VAR_PEN_LIFT_MARK != LAB_MAGIC) {
        st->prev_raw_x = raw_x;
        st->prev_raw_y = raw_y;
        st->hold_x     = raw_x;
        st->hold_y     = raw_y;
        st->is_moving  = 0u;
        st->move_hold  = 0u;
        st->was_sweep  = 0u;
    } else {
        int32_t dx = iabs32((int32_t)raw_x - (int32_t)st->prev_raw_x);
        int32_t dy = iabs32((int32_t)raw_y - (int32_t)st->prev_raw_y);
        st->prev_raw_x = raw_x;
        st->prev_raw_y = raw_y;
        if ((dx + dy) >= 20) {
            st->is_moving = 1u;
            st->move_hold = 40u;
        } else if (st->move_hold > 0u) {
            st->move_hold--;
            if (st->move_hold == 0u) st->is_moving = 0u;
        }
    }

    if ((st->flags & FLAG_SWEEP_HOLD) && st->was_sweep && VAR_PEN_LIFT_MARK == LAB_MAGIC) {
        st->was_sweep = 0u;
        VAR_STG1_OUT_X = st->hold_x;
        VAR_STG1_OUT_Y = st->hold_y;
    } else {
        st->was_sweep = 0u;
        st->hold_x = raw_x;
        st->hold_y = raw_y;
        VAR_STG1_OUT_X = raw_x;
        VAR_STG1_OUT_Y = raw_y;
    }
    VAR_PEN_LIFT_MARK = LAB_MAGIC;
}

/* =========================================================================
 * 7. USB Telemetry Sender & Command Hook (EP03 OUT -> EP83 IN 02 E1 ...)
 * ========================================================================= */
static int ep83_in_busy(void) {
    uint32_t b1 = VAR_EP83_CMD_BD;
    if (b1 != 0u && ((*(volatile uint8_t *)b1) & 0x80u)) return 1;
    uint32_t b2 = VAR_EP83_TX_BD;
    if (b2 != 0u && ((*(volatile uint8_t *)b2) & 0x80u)) return 1;
    return 0;
}

static __attribute__((noinline)) void put_u16(volatile uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static int try_send_telem(volatile CfwLabState *st, uint8_t page) {
    if (ep83_in_busy()) return 0;
    volatile uint8_t *tx = USB_IN_BUF;
    tx[0] = 0x02u;
    tx[1] = 0xE1u;
    tx[2] = page;
    for (int i = 3; i < 10; i++) tx[i] = 0u;

    if (page == 0u) {
        put_u16(&tx[3], st->max_sample_x);
        put_u16(&tx[5], st->max_sample_y);
        tx[7] = (uint8_t)VAR_AGC_X;
        tx[8] = (uint8_t)VAR_AGC_Y;
        tx[9] = VAR_PR2_CUR;
    } else if (page == 1u) {
        put_u16(&tx[3], st->clip_samples);
        put_u16(&tx[5], st->frame_us_last);
        put_u16(&tx[7], st->scan_us_last);
        tx[9] = (uint8_t)(st->total_press_sweeps & 0xFFu);
    } else if (page == 2u) {
        put_u16(&tx[3], st->peak_sum_x);
        put_u16(&tx[5], st->peak_sum_y);
        put_u16(&tx[7], st->frame_us_max);
        tx[9] = (uint8_t)VAR_PEN_FOUND;
    } else if (page == 3u) {
        put_u16(&tx[3], st->snap_x[0]);
        put_u16(&tx[5], st->snap_x[1]);
        put_u16(&tx[7], st->snap_x[2]);
        tx[9] = st->peak_idx_x;
    } else if (page == 4u) {
        put_u16(&tx[3], st->snap_x[3]);
        put_u16(&tx[5], st->snap_x[4]);
        put_u16(&tx[7], st->snap_y[2]);
        tx[9] = st->peak_idx_y;
    } else if (page == 5u) {
        put_u16(&tx[3], st->snap_y[0]);
        put_u16(&tx[5], st->snap_y[1]);
        put_u16(&tx[7], st->snap_y[3]);
        tx[9] = st->coil_ticks;
    } else if (page == 6u) {
        put_u16(&tx[3], st->snap_y[4]);
        tx[5] = st->adcs;
        tx[6] = st->tsamp;
        tx[7] = st->agc_cap;
        tx[8] = st->adc_samples;
        tx[9] = st->flags;
    } else if (page == 7u) {
        tx[3] = st->osc_done;
        tx[4] = st->osc_agc;
        tx[5] = st->osc_pr2;
        tx[6] = st->osc_coil_id;
        tx[7] = st->osc_settle_x10;
        tx[8] = st->osc_adcs;
        tx[9] = st->osc_tsamp;
    } else if (page >= 8u && page <= 18u) {
        uint32_t base = (uint32_t)(page - 8u) * 3u;
        for (uint32_t k = 0u; k < 3u; k++) {
            uint16_t v = ((base + k) < 32u) ? st->osc_buf[base + k] : 0u;
            put_u16(&tx[3u + k * 2u], v);
        }
        tx[9] = (uint8_t)base;
    } else if (page == 0xFFu) {
        tx[3] = 'L'; tx[4] = 'A'; tx[5] = 'B'; tx[6] = '4'; tx[7] = '2';
    }

    typedef uint32_t (*usb_send_fn)(uint32_t ep, uint32_t dir, uint32_t buf, uint32_t len);
    uint32_t h = ((usb_send_fn)0x9D013540u)(3u, 1u, 0xA0001120u, 10u);
    VAR_EP83_CMD_BD = h;
    VAR_EP83_TX_BD  = h;
    return 1;
}

void cfw_lab_usb_cmd(void) {
    volatile uint8_t *rx = USB_OUT_BUF;
    if (rx[0] == 0x02u && rx[1] == 0xE0u) {
        volatile CfwLabState *st = lab_get_state();
        uint8_t sub = rx[2];
        if (sub == 0x01u) {
            uint8_t ac = rx[3];
            if ((ac & 0x7Fu) > 30u) ac = (ac & 0x80u) | 30u;
            st->agc_cap     = ac;
            st->adcs        = (rx[4] <= 4u) ? rx[4] : 4u;
            st->tsamp       = (rx[5] >= 1u && rx[5] <= 32u) ? rx[5] : 2u;
            st->coil_ticks  = (rx[6] >= 8u && rx[6] <= 36u) ? rx[6] : 18u;
            st->adc_samples = (rx[7] >= 4u && rx[7] <= 32u) ? rx[7] : 16u;
            st->settle_x10  = (rx[8] >= 4u && rx[8] <= 90u) ? rx[8] : 36u;
            st->flags       = rx[9];
            st->max_sample_x = 0u;
            st->max_sample_y = 0u;
            st->clip_samples = 0u;
            st->frame_us_max = 0u;
            st->telem_page = 6u;
            st->telem_pending = try_send_telem(st, 6u) ? 0u : 1u;
        } else if (sub == 0x06u) {
            st->press_div = (rx[3] >= 1u) ? rx[3] : 28u;
            st->telem_page = 1u;
            st->telem_pending = try_send_telem(st, 1u) ? 0u : 1u;
        } else if (sub == 0x07u) {
            st->precharge_x10 = (rx[3] <= 180u) ? rx[3] : 180u;
            st->max_sample_x = 0u;
            st->max_sample_y = 0u;
            st->clip_samples = 0u;
            st->frame_us_max = 0u;
            st->telem_page = 6u;
            st->telem_pending = try_send_telem(st, 6u) ? 0u : 1u;
        } else if (sub == 0x02u) {
            uint8_t pg = rx[3];
            st->telem_page = pg;
            st->telem_pending = try_send_telem(st, pg) ? 0u : 1u;
        } else if (sub == 0x03u) {
            st->max_sample_x = 0u;
            st->max_sample_y = 0u;
            st->clip_samples = 0u;
            st->frame_us_max = 0u;
            st->telem_page = 0u;
            st->telem_pending = try_send_telem(st, 0u) ? 0u : 1u;
        } else if (sub == 0x04u) {
            st->osc_axis = (rx[3] != 0u) ? 1u : 0u;
            st->osc_done = 0u;
            st->osc_arm  = 1u;
            st->telem_page = 7u;
            st->telem_pending = try_send_telem(st, 7u) ? 0u : 1u;
        } else if (sub == 0x05u) {
            st->telem_page = 0xFFu;
            st->telem_pending = try_send_telem(st, 0xFFu) ? 0u : 1u;
        }
        rx[0] = 0u;
        rx[1] = 0u;
        return;
    }
    ((void (*)(void))0x9D00A300u)();
}

static inline uint16_t clamp_u16(uint32_t v) {
    return (v > 65535u) ? 65535u : (uint16_t)v;
}

void cfw_usb_tx_wrapper(void) {
    volatile CfwLabState *st = lab_get_state();
    if (VAR_PEN_FOUND >= 4u && VAR_SCAN_MODE == 2u) {
        uint32_t now = read_cp0_count();
        if (st->last_frame_cp0 != 0u) {
            uint32_t dt_us = (now - st->last_frame_cp0) / 30u;
            st->frame_us_last = clamp_u16(dt_us);
            if (dt_us < 20000u && dt_us > (uint32_t)st->frame_us_max) {
                st->frame_us_max = (uint16_t)dt_us;
            }
        }
        st->last_frame_cp0 = now;
        st->scan_us_last = clamp_u16(st->scan_cycles_acc / 30u);
        st->scan_cycles_acc = 0u;

        for (int i = 0; i < 5; i++) {
            st->snap_x[i] = clamp_u16(COIL_BLK_X->raw[i].adc_sum);
            st->snap_y[i] = clamp_u16(COIL_BLK_Y->raw[i].adc_sum);
        }
        st->peak_sum_x = clamp_u16(COIL_BLK_X->sorted[0].adc_sum);
        st->peak_sum_y = clamp_u16(COIL_BLK_Y->sorted[0].adc_sum);
        st->peak_idx_x = COIL_BLK_X->sorted[0].idx;
        st->peak_idx_y = COIL_BLK_Y->sorted[0].idx;
    } else if (VAR_PEN_FOUND < 4u) {
        st->last_frame_cp0 = 0u;
        st->scan_cycles_acc = 0u;
    }

    if (st->telem_pending) {
        if (try_send_telem(st, st->telem_page)) {
            st->telem_pending = 0u;
        }
    }

    ((void (*)(void))0x9D00A8DCu)();
}

/* =========================================================================
 * 8. cfw_post_tx_schedule — Adaptive / No-Pressure Decimator + Mode2 Skip
 *    Returns next main_phase (2 = stock, 0 = skip mode 2 when FLAG_SKIP_MODE2)
 * ========================================================================= */
uint32_t cfw_post_tx_schedule(void) {
    volatile CfwLabState *st = lab_get_state();
    uint8_t mode = VAR_SCAN_MODE;

    if (VAR_PEN_FOUND < 4u) {
        st->xy_since_press = 0u;
        st->is_moving = 0u;
        st->move_hold = 0u;
        st->was_sweep = 0u;
        if (mode != 0u) VAR_SCAN_MODE = 0u;
        return 2u;
    }

    VAR_EKEY_DIV = 0u;

    if (mode == 2u) {
        st->total_xy_frames++;
        st->xy_since_press++;
        uint32_t pk_x = COIL_BLK_X->sorted[0].adc_sum;
        uint32_t pk_y = COIL_BLK_Y->sorted[0].adc_sum;
        uint32_t no_press = ((st->flags & FLAG_NO_PRESSURE) || st->press_div == 255u) ? 1u : 0u;
        uint32_t div = st->is_moving ? (uint32_t)st->press_div : ((st->press_div >= 10u) ? 10u : (uint32_t)st->press_div);
        if (pk_x >= 900u && pk_y >= 900u && (no_press || st->xy_since_press < div)) {
            VAR_SCAN_MODE = 1u;
            VAR_SCAN_BUSY = 1u;
            return (st->flags & FLAG_SKIP_MODE2) ? 0u : 2u;
        }
        st->xy_since_press = 0u;
        st->total_press_sweeps++;
        st->was_sweep = 1u;
        VAR_SCAN_MODE = 0u;
    } else if (mode != 0u) {
        st->xy_since_press = 0u;
        st->was_sweep = 1u;
        VAR_SCAN_MODE = 0u;
    }
    return (st->flags & FLAG_SKIP_MODE2) ? 0u : 2u;
}

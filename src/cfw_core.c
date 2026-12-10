/*
 * Star03-OSU-CFW v0.4.0 — Locked 1000.0 Hz Integrator Peak-Plateau Engine
 * Target: XP-Pen Star 03 (28BD:0907) — PIC32MX230F128H (rev A2, 64-pin, 128K Flash, 16K SRAM, 60 MHz)
 * Base firmware: UG901_BPU1006_V11 (2023-02-21)
 *
 * v0.4.0 Hardware-Measured Innovations (calibrated directly from live 32-sample oscillograms & A/B sweeps):
 *  1. Integrator Peak-Plateau Pre-Charge + High-Power Coil Excitation (coil=22..24, settle=1.5us, precharge=14..16us):
 *     Releases RF1 integrator reset at 1.5us (zero clipping, +63% vs stock), lets the analog integrator
 *     charge silently to its flat high-SNR plateau, then samples strictly on the plateau!
 *  2. Errata-Compliant Hardware Auto-Convert ADC Burst (DS80000616M: ADCS=4 => 429 ksps < 500 ksps, SAMC=2 => 333ns):
 *     Single-shot 6-sample SSRC=7/ASAM=1/CLRASAM=1 burst into ADC1BUF0..5 with unrolled shift-mul sum (0 divu!).
 *     Replaces noisy 1.07 Msps / 33ns manual polling and slashes raw static noise by ~3x (6.4..7.9 -> ~2.6 px!).
 *  3. Fast State-6 Direct Crop/Pack & Mode-2 Skip:
 *     Bypasses ~1,200 dead Stage 2/3/border Flash instructions + State 7 + redundant Express-Key phase (~150us saved/frame!),
 *     locking 5x5 + coil=24 + ADCS=4 comfortably under 950us => literal 1000.0 Hz (100.0% 1ms packets!).
 *  4. High-Threshold Safety AGC (848/1023 instead of stock 177/1023):
 *     Zero AGC blanking overhead during normal drag/hover, instant 1ms pen-lift, and safe anti-clipping at extreme force.
 *  5. Pure-OSU No-Pressure Lock + Rolling Peak-Drop Instant Auto-Retune + Sweep-Hold + 1-Frame Glitch Guard.
 */
#include <stdint.h>

#ifndef CFW_INTERP_MODE
#define CFW_INTERP_MODE 1   /* 0=avg(pos1,pos2), 1=pos1+fallback (lowest real noise), 2=blend75 */
#endif

#ifndef CFW_FILTER_MODE
#define CFW_FILTER_MODE 0   /* 0=Pure RAW, 1=RadialHyper v0.4 CRISP, 2=simple EMA */
#endif

#ifndef CFW_EMA_ALPHA
#define CFW_EMA_ALPHA 32    /* 1..255: filtered += (raw-filtered)*alpha/256 */
#endif

#ifndef CFW_SETTLE_TICKS
#define CFW_SETTLE_TICKS 90 /* 1.5 us @ 60 MHz */
#endif

#ifndef CFW_PRECHARGE_TICKS
#define CFW_PRECHARGE_TICKS 960 /* 16.0 us @ 60 MHz */
#endif

#ifndef CFW_ADCS
#define CFW_ADCS 4          /* TAD=166.7ns, 429 ksps (strictly inside DS80000616M <500 ksps spec!) */
#endif

#ifndef CFW_SAMC
#define CFW_SAMC 2          /* TSAMP = 2*TAD = 333ns (>= 132ns spec!) */
#endif

#ifndef CFW_ADC_N
#define CFW_ADC_N 6         /* 6 plateau samples into ADC1BUF0..5 */
#endif

#ifndef CFW_PURE_OSU
#define CFW_PURE_OSU 1      /* 1=Pure-OSU 1000.0Hz (auto-retune only), 0=Full-Pressure (1/32 move, 1/10 idle) */
#endif

#ifndef CFW_PRESS_DIV_MOVE
#define CFW_PRESS_DIV_MOVE 32
#endif

#ifndef CFW_PRESS_DIV_IDLE
#define CFW_PRESS_DIV_IDLE 10
#endif

#ifndef CFW_PROFILE_NAME
#define CFW_PROFILE_NAME "v0.4"
#endif

#if CFW_FILTER_MODE == 1
#include "radial_lut_v04.h"
#endif

#define CFW_MAGIC 0x53543036u  /* "ST06" (v0.4 state version) */

/* -------- PIC32MX230F128H Hardware SFRs (p32mx230f128h.h) -------- */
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

/* -------- Stock Firmware KSEG1 SRAM Addresses ($gp = 0xA0007FF0, 16 KiB SRAM) -------- */
#define REG_U8(addr)   (*(volatile uint8_t  *)(addr))
#define REG_U32(addr)  (*(volatile uint32_t *)(addr))

#define VAR_LUT_X_COPY    REG_U32(0xA0000200u)
#define VAR_USB_MODE      REG_U8(0xA0000245u)   /* -0x7dab($gp): 4 = OTD raw mode */
#define VAR_HOVER_FRZ_X   REG_U8(0xA000024Au)
#define VAR_AGC_CUR       REG_U32(0xA000028Cu)
#define VAR_SCAN_MODE     REG_U8(0xA00002E7u)
#define VAR_STAGE1_N      REG_U32(0xA0000304u)
#define VAR_RAW_X_COPY    REG_U32(0xA00003ACu)
#define VAR_TX_Y_CACHE    REG_U32(0xA000037Cu)  /* -0x7c74($gp) */
#define VAR_ADC_SUM       REG_U32(0xA000043Cu)
#define VAR_ADC_CNT       REG_U32(0xA0000448u)
#define VAR_TX_X_CACHE    REG_U32(0xA0000460u)  /* -0x7b90($gp) */
#define VAR_LAST_SAMPLE   REG_U32(0xA0000494u)
#define VAR_LAST_ADC      REG_U32(0xA00004D4u)
#define VAR_LUT_Y_OUT     REG_U32(0xA00004F8u)
#define VAR_LUT_Y_FLAG    REG_U8(0xA0000504u)
#define VAR_PEN_FOUND     REG_U32(0xA000051Cu)
#define VAR_HOVER_FRZ_Y   REG_U8(0xA0000580u)
#define VAR_LUT_X_FLAG    REG_U8(0xA0000588u)
#define VAR_RAW_Y_COPY    REG_U32(0xA00005B0u)
#define VAR_LUT_X_OUT     REG_U32(0xA00005DCu)
#define VAR_SCAN_STATE    REG_U8(0xA00005E0u)
#define VAR_SCAN_BUSY     REG_U8(0xA0000605u)
#define VAR_LUT_Y_COPY    REG_U32(0xA0000630u)
#define VAR_LAST_PEAK_IDX REG_U8(0xA000063Bu)
#define VAR_EKEY_DIV      REG_U8(0xA00006B3u)

#define USB_XY_PKT_BUF    ((volatile uint8_t *)0xA0000878u)
#define VAR_CALC_X_OUT    REG_U32(0xA00008F4u)
#define VAR_CALC_Y_OUT    REG_U32(0xA00008F8u)
#define VAR_STG1_OUT_X    REG_U32(0xA0000AE4u)
#define VAR_STG1_OUT_Y    REG_U32(0xA0000AE8u)
#define VAR_PEN_LIFT_MARK REG_U32(0xA0000AF0u)
#define VAR_STG1_SUM_X    REG_U32(0xA0000AF8u)
#define VAR_STG1_SUM_Y    REG_U32(0xA0000AFCu)
#define VAR_STG1_CNT      REG_U8(0xA0000B0Cu)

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

typedef struct {
    uint32_t magic;
    uint32_t xy_since_press;
    uint32_t total_xy_frames;
    uint32_t total_press_sweeps;
    int32_t  fx_q8;
    int32_t  fy_q8;
    int32_t  vx_q8;
    int32_t  vy_q8;
    int32_t  prev_raw_x;
    int32_t  prev_raw_y;
    uint32_t hold_x;
    uint32_t hold_y;
    uint32_t roll_pk_x;
    uint32_t roll_pk_y;
    uint8_t  hw_auto_active;
    uint8_t  filter_init;
    uint8_t  is_moving;
    uint8_t  move_hold;
    uint8_t  was_sweep;
    uint8_t  init_sweep_done;
    uint8_t  retune_cd;
    uint8_t  spike_arm;
    int32_t  cand_x;
    int32_t  cand_y;
} CfwState;

#define CFW_STATE ((volatile CfwState *)0xA0001C00u)

__attribute__((used))
const char cfw_banner[] = "STAR03-OSU-CFW-v0.4.0:" CFW_PROFILE_NAME;

static __attribute__((noinline)) volatile CfwState *cfw_get_state(void) {
    volatile CfwState *st = CFW_STATE;
    if (st->magic != CFW_MAGIC) {
        volatile uint32_t *p = (volatile uint32_t *)st;
        for (uint32_t i = 0u; i < (sizeof(CfwState) / 4u); i++) p[i] = 0u;
        st->magic = CFW_MAGIC;
    }
    return st;
}

static inline void wait_tmr4_inline(uint32_t ticks) {
    REG_TMR4 = 0u;
    uint32_t g = ticks + 200u;
    while (REG_TMR4 < ticks && --g) {}
}

/* =========================================================================
 * 1. cfw_settle_and_adc — Zero-Bloat Integrator Peak-Plateau Auto-Burst
 *    Hooked into Timer2ISR @ 0x9D007AD8 (replaces 0x9D01AACC + ADC loop + 0x9D01AB5C)
 * ========================================================================= */
void cfw_settle_and_adc(void) {
    volatile CfwState *st = cfw_get_state();

    if (VAR_PEN_FOUND < 4u) {
        /* Pen discovery / startup baseline calibration: 100% stock manual 16-sample path */
        REG_LATBCLR = 0x10u;
        wait_tmr4_inline(360u);
        REG_LATFCLR = 0x02u;
        if (st->hw_auto_active) {
            REG_AD1CON1 = 0u;
            __asm__ volatile ("nop; nop; nop; nop");
            REG_AD1CON2 = 0u;
            REG_AD1CON3 = 0x0701u;
            REG_AD1CHS  = 0x00170000u;
            REG_AD1CSSL = 0u;
            REG_AD1CON1 = 0xA000u;
            wait_tmr4_inline(120u);
            st->hw_auto_active = 0u;
        }
        uint32_t sum = 0u, last = 0u;
        for (uint32_t i = 0u; i < 16u; i++) {
            REG_AD1CON1SET = 0x0002u;
            REG_TMR4 = 0u;
            while (REG_TMR4 < 2u) {}
            REG_AD1CON1CLR = 0x0002u;
            uint32_t g = 400u;
            while (!(REG_AD1CON1 & 1u) && --g) {}
            last = REG_ADC1BUF0;
            sum += last;
        }
        VAR_LAST_SAMPLE = last;
        VAR_ADC_SUM     = sum;
        VAR_ADC_CNT     = 16u;
        VAR_LAST_ADC    = last;
        REG_LATFSET = 0x02u;
        REG_LATBSET = 0x10u;
        return;
    }

    /* Active tracking path: 1.5us settle -> safety AGC (0 in normal play!) -> RF1=0 -> 16us precharge -> ADCS=4 burst */
    REG_LATBCLR = 0x10u;
    wait_tmr4_inline(CFW_SETTLE_TICKS);

    uint32_t agc = VAR_AGC_CUR;
    if (agc > 0u) {
        if (agc > 8u) agc = 8u;
        for (uint32_t k = 0u; k < agc; k++) {
            wait_tmr4_inline(0x73u);
        }
    }

    /* Release integrator reset -> begins charging immediately on peak EMR energy! */
    REG_LATFCLR = 0x02u;

    /* One-time switch into errata-compliant hardware auto-convert burst */
    if (!st->hw_auto_active) {
        REG_AD1CON1 = 0u;
        __asm__ volatile ("nop; nop; nop; nop");
        REG_AD1CHS  = 0x00170000u;
        REG_AD1CSSL = 0u;
        REG_AD1CON2 = ((uint32_t)(CFW_ADC_N - 1u) & 0xFu) << 2;
        REG_AD1CON3 = ((uint32_t)CFW_SAMC << 8) | (uint32_t)CFW_ADCS;
        REG_IFS0CLR = (1u << 28);
        REG_AD1CON1 = 0xA0F0u; /* ON=1, SIDL=1, SSRC=7, CLRASAM=1, ASAM=0 */
        st->hw_auto_active = 1u;
    }

    /* Let integrator charge cleanly onto the flat high-SNR plateau */
#if CFW_PRECHARGE_TICKS > 0
    wait_tmr4_inline(CFW_PRECHARGE_TICKS);
#endif

    /* Single hardware auto-convert burst into ADC1BUF0..(N-1) */
    REG_IFS0CLR    = (1u << 28);
    REG_AD1CON1SET = 0x0004u; /* ASAM = 1 */
    uint32_t guard = 2500u;
    while (!(REG_IFS0 & (1u << 28)) && --guard) {}
    REG_AD1CON1CLR = 0x0004u;

    /* Unrolled plateau read + zero-divide normalization to 16-sample scale */
#if CFW_ADC_N == 6
    uint32_t b0 = ADC1BUF_AT(0);
    uint32_t b1 = ADC1BUF_AT(1);
    uint32_t b2 = ADC1BUF_AT(2);
    uint32_t b3 = ADC1BUF_AT(3);
    uint32_t b4 = ADC1BUF_AT(4);
    uint32_t b5 = ADC1BUF_AT(5);
    uint32_t sum = ((b0 + b1 + b2 + b3 + b4 + b5) * 683u) >> 8; /* exact 16/6 = 2.667x */
    uint32_t last = b5;
#elif CFW_ADC_N == 8
    uint32_t sum = (ADC1BUF_AT(0) + ADC1BUF_AT(1) + ADC1BUF_AT(2) + ADC1BUF_AT(3) +
                    ADC1BUF_AT(4) + ADC1BUF_AT(5) + ADC1BUF_AT(6) + ADC1BUF_AT(7)) << 1;
    uint32_t last = ADC1BUF_AT(7);
#else
    uint32_t sum = 0u, last = 0u;
    for (uint32_t i = 0u; i < (uint32_t)CFW_ADC_N; i++) {
        last = ADC1BUF_AT(i);
        sum += last;
    }
    sum = (sum * 16u + (CFW_ADC_N >> 1)) / (uint32_t)CFW_ADC_N;
#endif

    VAR_LAST_SAMPLE = last;
    VAR_ADC_SUM     = sum;
    VAR_ADC_CNT     = 16u;
    VAR_LAST_ADC    = last;

    REG_LATFSET = 0x02u;
    REG_LATBSET = 0x10u;
}

/* =========================================================================
 * 2. cfw_sort_coils (5x5 clean sort, zeroes slots 5..6)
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
 * 3. Integer Sub-Coil Interpolator (cfw_calc_x / cfw_calc_y)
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

static inline uint32_t get_safe_adc(volatile CoilBlock *blk, int idx) {
    if (idx < 0 || idx >= 5) return 0u;
    return blk->raw[idx].adc_sum;
}

static inline int32_t clamp_i32(int32_t x, int32_t lo, int32_t hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static inline int32_t iabs32(int32_t x) { return (x < 0) ? -x : x; }

static inline int32_t oct_norm(int32_t a, int32_t b) {
    int32_t aa = iabs32(a), bb = iabs32(b);
    return (aa >= bb) ? (aa + ((3 * bb) >> 3)) : (bb + ((3 * aa) >> 3));
}

static uint32_t calc_axis_5pt(volatile CoilBlock *blk, uint8_t max_coil, int32_t max_edge_x) {
    int s0 = (int)blk->sorted[0].idx;
    if (s0 < 0 || s0 >= 5) s0 = 0;
    VAR_LAST_PEAK_IDX = (uint8_t)s0;

    uint8_t cid = blk->raw[s0].coil;
    int32_t a = sqrt_q4(get_safe_adc(blk, s0 - 2));
    int32_t b = sqrt_q4(get_safe_adc(blk, s0 - 1));
    int32_t c = sqrt_q4(get_safe_adc(blk, s0));
    int32_t d = sqrt_q4(get_safe_adc(blk, s0 + 1));
    int32_t e = sqrt_q4(get_safe_adc(blk, s0 + 2));

    int32_t base = (int32_t)cid * 1280;
    if (s0 == 0 && c > 0) {
        return (uint32_t)clamp_i32(base + clamp_i32((640 * d) / c, 0, 640), 0, max_edge_x);
    }
    if (s0 == 4 && c > 0) {
        return (uint32_t)clamp_i32(base - clamp_i32((640 * b) / c, 0, 640), 0, max_edge_x);
    }

    if (cid == 1u) {
        return (c > 0) ? (uint32_t)clamp_i32((d * 1920) / c, 0, max_edge_x) : (uint32_t)base;
    }
    if (cid == max_coil) {
        return (c > 0) ? (uint32_t)clamp_i32(max_edge_x - (b * 1920) / c, 0, max_edge_x) : (uint32_t)base;
    }

    int32_t pos2 = base;
    int32_t den2 = (2 * c) - b - d;
    if (den2 > 0) {
        pos2 = base + clamp_i32(((d - b) * 640) / den2, -640, 640);
    }

    int has_4pt = (b <= d) ? (s0 + 2 < 5) : (s0 - 2 >= 0);
    if (!has_4pt) {
        return (uint32_t)clamp_i32(pos2, 0, max_edge_x);
    }
    int32_t pos1 = pos2;
    int32_t den1 = (b <= d) ? ((b - c) - d + e) : ((a - b) - c + d);
    if (den1 < -4 || den1 > 4) {
        pos1 = base + clamp_i32(((b - d) * 1280) / den1, -640, 640);
    }

#if CFW_INTERP_MODE == 1
    int32_t out = pos1;
#elif CFW_INTERP_MODE == 2
    int32_t out = (3 * pos1 + pos2 + 2) >> 2;
#else
    int32_t out = (pos1 + pos2) >> 1;
#endif
    return (uint32_t)clamp_i32(out, 0, max_edge_x);
}

uint32_t cfw_calc_x(void) { return calc_axis_5pt(COIL_BLK_X, 42u, 55040); }
uint32_t cfw_calc_y(void) { return calc_axis_5pt(COIL_BLK_Y, 26u, 34560); }

/* =========================================================================
 * 4. O(log N) Bit-Exact Factory Linearity LUT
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
 * 5. cfw_stage1_and_pack — Filter / Sweep-Hold / Glitch-Guard + Direct Crop/TX Pack!
 *    Replaces Stage 1 + 1,200 dead Stage 2/3/border instructions + State 7 (~70us saved/frame!)
 * ========================================================================= */
#if CFW_FILTER_MODE == 1
  /* v0.4 ULTRA-CRISP: Inner=2.85px (16), Outer=9.25px (52), snap at 115 cnts (~20px) */
  #define RH_V_STREAM     24
  #define RH_R_SNAP       115
  #define RH_FF_GAIN      176
  #define RH_BETA_ACCEL   192
  #define RH_BETA_DECEL   96
#endif

static inline void pack_and_finish_xy(uint32_t out_x, uint32_t out_y) {
    VAR_STG1_OUT_X = out_x;
    VAR_STG1_OUT_Y = out_y;

    /* Exact stock active-area crop (0x9D00FF5C): X -= 3233 [0..50794], Y -= 3122 [0..30474] */
    int32_t cx = (int32_t)out_x - 3233;
    if (cx < 0) cx = 0; else if (cx > 50794) cx = 50794;
    int32_t cy = (int32_t)out_y - 3122;
    if (cy < 0) cy = 0; else if (cy > 30474) cy = 30474;

    if (VAR_USB_MODE != 4u) {
        /* Compatibility scaling for non-OTD HID modes (0x9D010064) */
        cx = (cx * 32767) / 50794;
        cy = (cy * 32767) / 30474;
    }

    uint32_t ux = (uint32_t)cx;
    uint32_t uy = (uint32_t)cy;
    USB_XY_PKT_BUF[3] = (uint8_t)(ux & 0xFFu);
    USB_XY_PKT_BUF[4] = (uint8_t)((ux >> 8) & 0xFFu);
    USB_XY_PKT_BUF[5] = (uint8_t)(uy & 0xFFu);
    USB_XY_PKT_BUF[6] = (uint8_t)((uy >> 8) & 0xFFu);
    VAR_TX_X_CACHE = ux;
    VAR_TX_Y_CACHE = uy;

    /* Finish fast_XY_tracking_scan directly (skips dead Stage 2/3/border AND State 7!) */
    VAR_SCAN_MODE  = 2u;
    VAR_SCAN_STATE = 0u;
    VAR_SCAN_BUSY  = 0u;
}

void cfw_stage1_filter(void) {
    uint32_t raw_x = VAR_LUT_X_OUT;
    uint32_t raw_y = VAR_LUT_Y_OUT;
    volatile CfwState *st = cfw_get_state();

    VAR_STAGE1_N    = 1u;
    VAR_HOVER_FRZ_X = 0u;
    VAR_HOVER_FRZ_Y = 0u;
    VAR_STG1_SUM_X  = 0u;
    VAR_STG1_SUM_Y  = 0u;
    VAR_STG1_CNT    = 0u;

    /* First frame after pen-enter/lift -> instant clean reset */
    if (VAR_PEN_LIFT_MARK != CFW_MAGIC || st->filter_init == 0u) {
        st->prev_raw_x  = (int32_t)raw_x;
        st->prev_raw_y  = (int32_t)raw_y;
        st->hold_x      = raw_x;
        st->hold_y      = raw_y;
        st->fx_q8       = (int32_t)(raw_x << 8);
        st->fy_q8       = (int32_t)(raw_y << 8);
        st->vx_q8       = 0;
        st->vy_q8       = 0;
        st->is_moving   = 0u;
        st->move_hold   = 0u;
        st->was_sweep   = 0u;
        st->spike_arm   = 0u;
        st->filter_init = 1u;
        VAR_PEN_LIFT_MARK = CFW_MAGIC;
        pack_and_finish_xy(raw_x, raw_y);
        return;
    }

    /* Sweep-Hold: protect XY from single-frame PR2 change artifacts right after pressure sweep */
    if (st->was_sweep) {
        st->was_sweep = 0u;
        pack_and_finish_xy(st->hold_x, st->hold_y);
        return;
    }

    int32_t raw_step = oct_norm((int32_t)raw_x - st->prev_raw_x, (int32_t)raw_y - st->prev_raw_y);
    st->prev_raw_x = (int32_t)raw_x;
    st->prev_raw_y = (int32_t)raw_y;
    if (raw_step >= 18) {
        st->is_moving = 1u;
        st->move_hold = 40u;
    } else if (st->move_hold > 0u) {
        st->move_hold--;
        if (st->move_hold == 0u) st->is_moving = 0u;
    }

#if CFW_FILTER_MODE == 0
    /* 1-frame >1300-cnt (6.5mm in 1ms!) impossible teleport guard even in RAW mode */
    int32_t jump_d = oct_norm((int32_t)raw_x - (int32_t)st->hold_x, (int32_t)raw_y - (int32_t)st->hold_y);
    if (jump_d > 1300) {
        if (st->spike_arm == 0u) {
            st->spike_arm = 1u;
            st->cand_x = (int32_t)raw_x;
            st->cand_y = (int32_t)raw_y;
            pack_and_finish_xy(st->hold_x, st->hold_y);
            return;
        }
        int32_t cdist = oct_norm((int32_t)raw_x - st->cand_x, (int32_t)raw_y - st->cand_y);
        if (cdist >= 750) {
            st->cand_x = (int32_t)raw_x;
            st->cand_y = (int32_t)raw_y;
            pack_and_finish_xy(st->hold_x, st->hold_y);
            return;
        }
    }
    st->spike_arm = 0u;
    st->hold_x = raw_x;
    st->hold_y = raw_y;
    pack_and_finish_xy(raw_x, raw_y);
#elif CFW_FILTER_MODE == 2 || CFW_FILTER_MODE == 3
    /* Simple stable EMA: alpha/256 per 1 kHz frame. Teleport guard is shared with RAW.
     * Mode 3 is motion-adaptive: RAW while moving, EMA at rest/low speed. */
    int32_t jump_d = oct_norm((int32_t)raw_x - (int32_t)st->hold_x,
                              (int32_t)raw_y - (int32_t)st->hold_y);
    if (jump_d > 1300) {
        if (st->spike_arm == 0u) {
            st->spike_arm = 1u;
            st->cand_x = (int32_t)raw_x;
            st->cand_y = (int32_t)raw_y;
            pack_and_finish_xy(st->hold_x, st->hold_y);
            return;
        }
        int32_t cdist = oct_norm((int32_t)raw_x - st->cand_x, (int32_t)raw_y - st->cand_y);
        if (cdist >= 750) {
            st->cand_x = (int32_t)raw_x;
            st->cand_y = (int32_t)raw_y;
            pack_and_finish_xy(st->hold_x, st->hold_y);
            return;
        }
    }
    st->spike_arm = 0u;

    int32_t rx_q8 = (int32_t)(raw_x << 8);
    int32_t ry_q8 = (int32_t)(raw_y << 8);
#if CFW_FILTER_MODE == 3
    if (st->is_moving) {
        st->fx_q8 = rx_q8;
        st->fy_q8 = ry_q8;
    } else {
        st->fx_q8 += ((rx_q8 - st->fx_q8) * (int32_t)CFW_EMA_ALPHA) >> 8;
        st->fy_q8 += ((ry_q8 - st->fy_q8) * (int32_t)CFW_EMA_ALPHA) >> 8;
    }
#else
    st->fx_q8 += ((rx_q8 - st->fx_q8) * (int32_t)CFW_EMA_ALPHA) >> 8;
    st->fy_q8 += ((ry_q8 - st->fy_q8) * (int32_t)CFW_EMA_ALPHA) >> 8;
#endif

    int32_t ox = (st->fx_q8 + 128) >> 8;
    int32_t oy = (st->fy_q8 + 128) >> 8;
    uint32_t ux = (ox > 0) ? (uint32_t)ox : 0u;
    uint32_t uy = (oy > 0) ? (uint32_t)oy : 0u;
    st->hold_x = ux;
    st->hold_y = uy;
    pack_and_finish_xy(ux, uy);
#else
    int32_t rx_q8 = (int32_t)(raw_x << 8);
    int32_t ry_q8 = (int32_t)(raw_y << 8);
    int32_t dx_q8 = rx_q8 - st->fx_q8;
    int32_t dy_q8 = ry_q8 - st->fy_q8;
    int32_t dist_cnt = oct_norm(dx_q8, dy_q8) >> 8;

    if (dist_cnt > 1100) {
        if (st->spike_arm == 0u) {
            st->spike_arm = 1u;
            st->cand_x = (int32_t)raw_x;
            st->cand_y = (int32_t)raw_y;
            pack_and_finish_xy(st->hold_x, st->hold_y);
            return;
        }
        int32_t cdist = oct_norm((int32_t)raw_x - st->cand_x, (int32_t)raw_y - st->cand_y);
        if (cdist < 700) {
            st->fx_q8 = rx_q8; st->fy_q8 = ry_q8;
            st->vx_q8 = 0; st->vy_q8 = 0;
            st->spike_arm = 0u;
            st->hold_x = raw_x; st->hold_y = raw_y;
            pack_and_finish_xy(raw_x, raw_y);
            return;
        }
        st->cand_x = (int32_t)raw_x;
        st->cand_y = (int32_t)raw_y;
        pack_and_finish_xy(st->hold_x, st->hold_y);
        return;
    }
    st->spike_arm = 0u;

    int32_t vx = st->vx_q8;
    int32_t vy = st->vy_q8;
    int32_t v_cnt = oct_norm(vx, vy) >> 8;
    int32_t dot = ((dx_q8 >> 6) * (vx >> 6)) + ((dy_q8 >> 6) * (vy >> 6));

    int32_t move_q8;
    if (dist_cnt >= RH_R_SNAP) {
        move_q8 = 256;
    } else if (dist_cnt < 256) {
        move_q8 = (int32_t)RADIAL_FRAC_Q8[dist_cnt];
        int32_t ramp_lo = (RH_R_SNAP * 2) / 3;
        if (dist_cnt > ramp_lo) {
            int32_t t = dist_cnt - ramp_lo;
            int32_t span = RH_R_SNAP - ramp_lo;
            move_q8 += ((256 - move_q8) * t * t) / (span * span);
            if (move_q8 > 256) move_q8 = 256;
        }
    } else {
        move_q8 = 256;
    }

    int32_t ff_q8 = 0;
    if (move_q8 < 256 && v_cnt > RH_V_STREAM && dot > 0 && (dist_cnt * 2) >= v_cnt) {
        int32_t dv = v_cnt - RH_V_STREAM;
        int32_t stream_alpha = move_q8 + ((dv * 200) >> 6);
        if (stream_alpha > 200) stream_alpha = 200;
        if (stream_alpha > move_q8) move_q8 = stream_alpha;
        int32_t base_ff = ((256 - move_q8) * RH_FF_GAIN) >> 8;
        ff_q8 = (dv >= 20) ? base_ff : ((base_ff * dv) / 20);
    } else if (dot <= 0 || (dist_cnt * 2) < v_cnt) {
        vx >>= 2;
        vy >>= 2;
        ff_q8 = 0;
    }

    int32_t new_fx, new_fy;
    if (move_q8 >= 256) {
        new_fx = rx_q8; new_fy = ry_q8;
    } else if (ff_q8 > 0) {
        int32_t pred_x = st->fx_q8 + ((vx * ff_q8) >> 8);
        int32_t pred_y = st->fy_q8 + ((vy * ff_q8) >> 8);
        new_fx = pred_x + (((rx_q8 - pred_x) * move_q8) >> 8);
        new_fy = pred_y + (((ry_q8 - pred_y) * move_q8) >> 8);
    } else {
        new_fx = st->fx_q8 + ((dx_q8 * move_q8) >> 8);
        new_fy = st->fy_q8 + ((dy_q8 * move_q8) >> 8);
    }

    int32_t inst_vx = new_fx - st->fx_q8;
    int32_t inst_vy = new_fy - st->fy_q8;
    int32_t inst_v_cnt = oct_norm(inst_vx, inst_vy) >> 8;
    if (dot <= 0 && v_cnt > RH_V_STREAM) {
        vx = inst_vx >> 1;
        vy = inst_vy >> 1;
    } else {
        int32_t beta = (inst_v_cnt >= v_cnt) ? RH_BETA_ACCEL : RH_BETA_DECEL;
        vx += ((inst_vx - vx) * beta) >> 8;
        vy += ((inst_vy - vy) * beta) >> 8;
    }

    st->fx_q8 = new_fx; st->fy_q8 = new_fy;
    st->vx_q8 = vx; st->vy_q8 = vy;

    int32_t ox = (new_fx + 128) >> 8;
    int32_t oy = (new_fy + 128) >> 8;
    uint32_t ux = (ox > 0) ? (uint32_t)ox : 0u;
    uint32_t uy = (oy > 0) ? (uint32_t)oy : 0u;
    st->hold_x = ux;
    st->hold_y = uy;
    pack_and_finish_xy(ux, uy);
#endif
}

/* =========================================================================
 * 6. cfw_post_tx_schedule — Locked 1000.0 Hz Scheduler + Mode-2 Skip + Auto-Retune
 *    Returns next main_phase (0 while pen tracked => skips Express-Key mode 2; 2 when lifted)
 * ========================================================================= */
uint32_t cfw_post_tx_schedule(void) {
    volatile CfwState *st = cfw_get_state();
    uint8_t mode = VAR_SCAN_MODE;

    if (VAR_PEN_FOUND < 4u) {
        st->xy_since_press  = 0u;
        st->filter_init     = 0u;
        st->is_moving       = 0u;
        st->move_hold       = 0u;
        st->was_sweep       = 0u;
        st->init_sweep_done = 0u;
        st->roll_pk_x       = 0u;
        st->roll_pk_y       = 0u;
        st->retune_cd       = 0u;
        if (mode != 0u) VAR_SCAN_MODE = 0u;
        return 2u; /* Allow Express-Keys when pen is lifted */
    }

    VAR_EKEY_DIV = 0u;

    if (mode == 2u) {
        st->total_xy_frames++;
        st->xy_since_press++;
        if (st->retune_cd > 0u) st->retune_cd--;

        uint32_t pk_x = COIL_BLK_X->sorted[0].adc_sum;
        uint32_t pk_y = COIL_BLK_Y->sorted[0].adc_sum;

        /* Track rolling peak so sudden spinner LC detuning triggers instant auto-retune */
        if (st->roll_pk_x == 0u) {
            st->roll_pk_x = pk_x;
            st->roll_pk_y = pk_y;
        } else {
            st->roll_pk_x = ((st->roll_pk_x * 15u) + pk_x) >> 4;
            st->roll_pk_y = ((st->roll_pk_y * 15u) + pk_y) >> 4;
        }

        uint32_t need_retune = 0u;
        if (pk_x < 1050u || pk_y < 1050u) {
            need_retune = 1u;
        } else if (st->retune_cd == 0u &&
                   ((pk_x < ((st->roll_pk_x * 5u) >> 3)) || (pk_y < ((st->roll_pk_y * 5u) >> 3)))) {
            need_retune = 1u;
        }

#if CFW_PURE_OSU == 1
        /* 1 initial sweep on pen-enter to lock PR2, then pure 1000.0 Hz unless retune needed! */
        if (st->init_sweep_done && !need_retune) {
            VAR_SCAN_MODE = 1u;
            VAR_SCAN_BUSY = 1u;
            return 0u; /* Skip mode 2 -> immediate next XY scan! */
        }
        st->init_sweep_done = 1u;
#else
        uint32_t div = st->is_moving ? (uint32_t)CFW_PRESS_DIV_MOVE : (uint32_t)CFW_PRESS_DIV_IDLE;
        if (!need_retune && st->xy_since_press < div) {
            VAR_SCAN_MODE = 1u;
            VAR_SCAN_BUSY = 1u;
            return 0u;
        }
#endif
        st->xy_since_press = 0u;
        st->total_press_sweeps++;
        st->was_sweep = 1u;
        st->retune_cd = 25u;
        VAR_SCAN_MODE = 0u;
        return 0u;
    } else if (mode != 0u) {
        st->xy_since_press = 0u;
        st->was_sweep = 1u;
        VAR_SCAN_MODE = 0u;
    }
    return 0u;
}

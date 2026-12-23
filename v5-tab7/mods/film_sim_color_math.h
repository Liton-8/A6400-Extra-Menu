#ifndef FILM_SIM_COLOR_MATH_H
#define FILM_SIM_COLOR_MATH_H

#include <stdint.h>

/* Fixed-point tone and color adjustments shared by FilmSim and its host tests. */
static int32_t clamp_i(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Strength: 0=100%, 1=75%, 2=50%, 3=25% */
static int32_t blend_val(int32_t stock_v, int32_t sim_v, uint8_t strength) {
    int32_t d = sim_v - stock_v;
    if (strength == 0u) return sim_v;
    if (strength == 1u) return stock_v + ((d * 3) >> 2);
    if (strength == 2u) return stock_v + (d >> 1);
    return stock_v + (d >> 2);
}

/* Apply Contrast (-3..+3), Shadows (-3..+3), and Highlights (-3..+3) to a 10-bit curve sample */
static uint16_t adjust_tone_10(uint16_t v10, int8_t contrast, int8_t shadows, int8_t highlights) {
    int32_t x = (int32_t)v10;
    if (contrast != 0) {
        int32_t d = x - 512;
        int32_t absd = d < 0 ? -d : d;
        int32_t bend = (d * (512 - absd)) >> 11;
        x += (bend * (int32_t)contrast) >> 1;
    }
    if (shadows != 0 && x < 512) {
        /* Bell curve peaking in deep/mid shadows (x ~ 200..300), zero at 0 and 512 */
        int32_t w = (x * (512 - x)) >> 11; /* peaks at 32 */
        x += (w * (int32_t)shadows) >> 1;
    }
    if (highlights != 0 && x > 512) {
        /* Bell curve peaking in highlights (x ~ 768), zero at 512 and 1024 */
        int32_t u = x - 512;
        int32_t w = (u * (512 - u)) >> 11; /* peaks at 32 */
        x += (w * (int32_t)highlights) >> 1;
    }
    return (uint16_t)clamp_i(x, 0, 1023);
}

/* Apply Strength, Saturation (-3..+3), Warmth (-3..+3), and Tint (-3..+3) to a 3x3 Q10 matrix */
static void tune_matrix9(const int16_t *stock9, const int16_t *sim9,
                         uint8_t strength, int8_t sat, int8_t warmth, int8_t tint,
                         int16_t *out9) {
    int32_t m[3][3];
    for (int r = 0; r < 3; r++) {
        m[r][0] = blend_val(stock9[r*3+0], sim9[r*3+0], strength);
        m[r][1] = blend_val(stock9[r*3+1], sim9[r*3+1], strength);
        m[r][2] = blend_val(stock9[r*3+2], sim9[r*3+2], strength);
    }

    if (sat != 0) {
        /* True Rec.709 colorimetric saturation M_out = S(k) * M, where S(k) = (1-k)*L + k*I.
         * k = (32 + sat * 5) / 32: -3..+3 -> 0.53x .. 1.47x chroma.
         * Always monotonic (+3 boosts chroma, -3 desaturates) even on muted film LUTs
         * (Classic Chrome / Polaroid / custom SD LUTs) and keeps B&W presets pure B&W! */
        int32_t k_q5 = 32 + (int32_t)sat * 5;
        for (int c = 0; c < 3; c++) {
            int32_t luma = (218 * m[0][c] + 732 * m[1][c] + 74 * m[2][c]) >> 10;
            for (int r = 0; r < 3; r++) {
                m[r][c] = luma + (((m[r][c] - luma) * k_q5) >> 5);
            }
        }
    }

    /* Per-channel WB gain multiplier in Q10 (1024 = 1.0x) */
    int32_t ch_gain[3];
    ch_gain[0] = 1024 + (int32_t)warmth * 30 + (int32_t)tint * 14; /* R */
    ch_gain[1] = 1024 - (int32_t)tint * 26;                        /* G */
    ch_gain[2] = 1024 - (int32_t)warmth * 30 + (int32_t)tint * 14; /* B */

    for (int r = 0; r < 3; r++) {
        int32_t m0 = m[r][0], m1 = m[r][1], m2 = m[r][2];
        if (warmth != 0 || tint != 0) {
            int32_t g = ch_gain[r];
            m0 = (m0 * g) >> 10;
            m1 = (m1 * g) >> 10;
            m2 = (m2 * g) >> 10;
        }
        out9[r*3+0] = (int16_t)clamp_i(m0, -2048, 3072);
        out9[r*3+1] = (int16_t)clamp_i(m1, -2048, 3072);
        out9[r*3+2] = (int16_t)clamp_i(m2, -2048, 3072);
    }
}

#endif /* FILM_SIM_COLOR_MATH_H */

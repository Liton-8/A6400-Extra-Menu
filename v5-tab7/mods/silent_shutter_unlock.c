/* SilentShutterUnlock (SMOD v2 — 2019 & 2021 Dual-Rev RAM-Only, V5.4.6-SKer)
 *
 * Lifts Sony ILCE-6400 FW 2.00 software mutual-exclusion locks while Silent Shooting is ON:
 *   - Picture Profile (PP1-PP10 + sub-items), Picture Effect, Auto HDR / DRO,
 *     Multi Frame NR, and Exposure Mode Lock (Auto/SCN/Panorama).
 *   - Keeps Flash/Strobe, BULB, Long Exposure NR, and Flickerless 100% stock (no misleading
 *     non-firing flash icon; zero mprotect / zero /dev/mem / zero video pipeline writes).
 *
 * Log: /tmp_bt/mods/silent_unlock.log
 */
#include <stdint.h>

#define SYSDEF_REFTBL_OFF 0x000208b8u
#define REFTBL_STRIDE     160u /* DefInh::GetFactorTblMax() */
#define REFTBL_FEATS      0x88eu
#define SSU_MAGIC         0x55535331u /* "1SSU" */
#define SSU_LOG_PATH      "/tmp_bt/mods/silent_unlock.log"

struct ssu_bss {
    uint32_t magic;
    uint32_t active;
    uint32_t bypass_cnt;
    uint32_t total_cnt;
    uint32_t saved_n;
    uint8_t  saved_mask[64]; /* up to 512 candidate bits saved for exact byte-for-byte restore */
};

extern uint8_t __smod_bss[] __attribute__((visibility("hidden")));
#define SSU_BSS ((struct ssu_bss *)__smod_bss)

static long sc3(long n, long a, long b, long c) {
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static uint32_t find_lib_base(const char *suffix, int suflen) {
    long fd = sc3(5 /* open */, (long)"/proc/self/maps", 0, 0);
    if (fd < 0) return 0u;
    char buf[256], line[192];
    int lpos = 0, got;
    uint32_t base = 0u;
    while (!base && (got = (int)sc3(3 /* read */, fd, (long)buf, sizeof(buf))) > 0) {
        for (int k = 0; k < got; k++) {
            char ch = buf[k];
            if (ch != '\n') {
                if (lpos + 1 < (int)sizeof(line)) line[lpos++] = ch;
                continue;
            }
            line[lpos] = 0;
            uint32_t lo = 0u, off = 0u;
            int i = 0;
            while (line[i] && line[i] != '-') {
                char c = line[i++];
                uint32_t d = (c >= '0' && c <= '9') ? (uint32_t)(c - '0')
                                                    : (uint32_t)((c | 0x20) - 'a' + 10);
                lo = (lo << 4) | d;
            }
            while (line[i] && line[i] != ' ') i++;
            while (line[i] == ' ') i++;
            while (line[i] && line[i] != ' ') i++;
            while (line[i] == ' ') i++;
            while (line[i] && line[i] != ' ') {
                char c = line[i++];
                uint32_t d = (c >= '0' && c <= '9') ? (uint32_t)(c - '0')
                                                    : (uint32_t)((c | 0x20) - 'a' + 10);
                off = (off << 4) | d;
            }
            if (off == 0u && lpos >= suflen) {
                int match = 1;
                for (int s = 0; s < suflen; s++) {
                    if (line[lpos - suflen + s] != suffix[s]) { match = 0; break; }
                }
                if (match) base = lo;
            }
            lpos = 0;
        }
    }
    sc3(6 /* close */, fd, 0, 0);
    return base;
}

static int is_silent_param(uint32_t p) {
    return p == 0x9983u || p == 0xa013u;
}

static int is_unlocked_param(uint32_t p) {
    /* Picture Profile */
    if (p == 0x9a53u || (p >= 0x9673u && p <= 0x9691u) || (p >= 0x9a47u && p <= 0x9a52u)) return 1;
    /* Picture Effect */
    if (p == 0x9754u || p == 0x9a19u) return 1;
    /* Auto HDR / DRO */
    if (p == 0x95ceu || p == 0x9818u || p == 0x95cbu) return 1;
    /* Multi Frame NR */
    if (p == 0x951eu || p == 0x9811u || p == 0x9989u || p == 0x9999u) return 1;
    /* Exposure / Shoot Mode (Auto / SCN / Panorama) */
    if (p == 0x95c8u || p == 0x95bdu || p == 0x963fu || p == 0x9813u ||
        p == 0x9b7fu || p == 0xc00du || p == 0xc0f1u) return 1;
    return 0;
}

__attribute__((visibility("hidden"))) int ssu_should_bypass(uint32_t src, uint32_t dst) {
    struct ssu_bss *s = SSU_BSS;
    s->total_cnt++;
    if (!s->active) return 0;
    if ((is_silent_param(src) && is_unlocked_param(dst)) ||
        (is_silent_param(dst) && is_unlocked_param(src))) {
        s->bypass_cnt++;
        return 1;
    }
    return 0;
}

typedef struct { uint16_t lo, hi; } range16_t;

__attribute__((visibility("hidden"))) const uint16_t SILENT_FACTORS[5] = { 0x0a83u, 0x0de2u, 0x114fu, 0x1296u, 0x13bbu };

/* 69 still target FeatureIds (Flash/Strobe intentionally kept stock) */
__attribute__((visibility("hidden"))) const range16_t TARGET_FEAT_RANGES[9] = {
    { 0x00b6u, 0x00b6u }, /* Auto HDR / DRO */
    { 0x00b8u, 0x00c4u }, /* Auto HDR / DRO levels */
    { 0x036du, 0x0376u }, /* MFNR / ISO */
    { 0x0379u, 0x0379u }, /* Picture Effect */
    { 0x037bu, 0x0387u }, /* Picture Effect sub-modes */
    { 0x03e8u, 0x03e9u }, /* Picture Effect extra */
    { 0x041bu, 0x041fu }, /* MFNR extra */
    { 0x0509u, 0x050au }, /* Picture Profile */
    { 0x07a2u, 0x07b7u }, /* Picture Profile sub-items */
};

/* 80 Auto / Superior Auto / SCN / Panorama FactorIds on FeatureId 0x0832 */
__attribute__((visibility("hidden"))) const range16_t EXP_FACTOR_RANGES[6] = {
    { 0x094bu, 0x0962u },
    { 0x0967u, 0x0968u },
    { 0x0b1fu, 0x0b4bu },
    { 0x0b8bu, 0x0b8bu },
    { 0x0b8du, 0x0b8du },
    { 0x0cdbu, 0x0ce1u },
};

static uint32_t apply_definh(int enable) {
    uint32_t base = find_lib_base("/libSysDef.so", 13);
    if (!base) return 0u;
    volatile uint32_t *tbl = (volatile uint32_t *)(uintptr_t)(base + SYSDEF_REFTBL_OFF);
    struct ssu_bss *s = SSU_BSS;
    uint32_t bit_idx = 0u, changed = 0u;

    for (int r = 0; r < 9; r++) {
        for (uint32_t feat = TARGET_FEAT_RANGES[r].lo; feat <= TARGET_FEAT_RANGES[r].hi; feat++) {
            if (feat >= REFTBL_FEATS) continue;
            for (int fi = 0; fi < 5; fi++) {
                uint32_t fac = SILENT_FACTORS[fi];
                volatile uint32_t *wp = &tbl[feat * REFTBL_STRIDE + (fac >> 5)];
                uint32_t mask = 1u << (fac & 31u);
                if (enable) {
                    if (*wp & mask) {
                        s->saved_mask[bit_idx >> 3] |= (uint8_t)(1u << (bit_idx & 7u));
                        *wp &= ~mask;
                        changed++;
                    }
                } else {
                    if (s->saved_mask[bit_idx >> 3] & (uint8_t)(1u << (bit_idx & 7u))) {
                        *wp |= mask;
                        changed++;
                    }
                }
                bit_idx++;
            }
        }
    }
    for (int r = 0; r < 6; r++) {
        for (uint32_t fac = EXP_FACTOR_RANGES[r].lo; fac <= EXP_FACTOR_RANGES[r].hi; fac++) {
            volatile uint32_t *wp = &tbl[0x0832u * REFTBL_STRIDE + (fac >> 5)];
            uint32_t mask = 1u << (fac & 31u);
            if (enable) {
                if (*wp & mask) {
                    s->saved_mask[bit_idx >> 3] |= (uint8_t)(1u << (bit_idx & 7u));
                    *wp &= ~mask;
                    changed++;
                }
            } else {
                if (s->saved_mask[bit_idx >> 3] & (uint8_t)(1u << (bit_idx & 7u))) {
                    *wp |= mask;
                    changed++;
                }
            }
            bit_idx++;
        }
    }
    if (enable) s->saved_n = bit_idx;
    return changed;
}

static void write_log(int enable, uint32_t inh_cnt) {
    char b[96];
    int n = 0;
    const char *p = enable ? "ssu on=1 inh=" : "ssu on=0 inh=";
    while (*p) b[n++] = *p++;
    for (int sh = 12; sh >= 0; sh -= 4) {
        uint32_t nib = (inh_cnt >> sh) & 0xfu;
        b[n++] = (char)(nib < 10u ? ('0' + nib) : ('a' + nib - 10u));
    }
    const char *r = " byp=";
    while (*r) b[n++] = *r++;
    uint32_t byp = SSU_BSS->bypass_cnt;
    for (int sh = 12; sh >= 0; sh -= 4) {
        uint32_t nib = (byp >> sh) & 0xfu;
        b[n++] = (char)(nib < 10u ? ('0' + nib) : ('a' + nib - 10u));
    }
    b[n++] = '\n';
    long fd = sc3(5, (long)SSU_LOG_PATH, 01 | 0100 | 02000, 0644);
    if (fd >= 0) {
        sc3(4, fd, (long)b, n);
        sc3(6, fd, 0, 0);
    }
}

__attribute__((visibility("default"))) void ssu_on(int reason) {
    (void)reason;
    struct ssu_bss *s = SSU_BSS;
    if (s->magic != SSU_MAGIC) {
        s->magic = SSU_MAGIC;
        s->active = 0u;
        s->bypass_cnt = 0u;
        s->total_cnt = 0u;
        s->saved_n = 0u;
        for (int i = 0; i < 64; i++) s->saved_mask[i] = 0u;
    }
    uint32_t inh = apply_definh(1);
    s->active = 1u;
    write_log(1, inh);
}

__attribute__((visibility("default"))) void ssu_off(int reason) {
    (void)reason;
    struct ssu_bss *s = SSU_BSS;
    s->active = 0u;
    uint32_t inh = apply_definh(0);
    write_log(0, inh);
}

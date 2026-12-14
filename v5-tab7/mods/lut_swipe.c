/* LutSwipe v1 — Right-Edge Swipe-Left Gesture to Summon Native ViewCreativeStyle LUT Wheel
 * for Sony ILCE-6400 FW 2.00 (2019 & 2021 Dual-Batch Universal).
 *
 * Ultra-lean 2-hook design (zero OSD hook, zero reloc_words, zero interference with Touch AF/Playback):
 *   - HOOK_PRS (WidgetSystem::onMousePress)  : 2019 +0x5f1ecc | 2021 +0x5f1e54 (12B)
 *   - HOOK_REL (WidgetSystem::onMouseRelease): 2019 +0x5f1dc0 | 2021 +0x5f1d48 (12B)
 *
 * Gesture on Live View (when MENU/Playback is NOT open):
 *   Touch near right edge (x >= 440) and swipe left (dx <= -45, |dy| <= 120)
 *   -> invokes /tmp_bt/mods/lut_summon.ptr ("LSUM") -> opens native transparent ViewCreativeStyle!
 */
#include <stdint.h>

__attribute__((visibility("hidden"))) extern uint8_t __smod_bss[];
#define g_libobj_base (((volatile uint32_t *)(__smod_bss + 0))[0])

#ifdef TARGET_ILCE6400_8257
/* Official retail ILCE-6400 FW 2.00 (2019 rev: libObj 20,860,436 B) */
#define OFF_SYS_GET_INST   0x005f0da9u
#define OFF_GET_POS        0x005f1091u
#define OFF_PRS_RET        0x005f1ed9u
#define OFF_REL_RET        0x005f1dcdu
#else
/* ILCE-6400 FW 2.00 (2021 factory rev: libObj 20,862,756 B, -0x78) */
#define OFF_SYS_GET_INST   0x005f0d31u
#define OFF_GET_POS        0x005f1019u
#define OFF_PRS_RET        0x005f1e61u
#define OFF_REL_RET        0x005f1d55u
#endif

#define OSD_W          640u
#define OSD_H          480u
#define OSD_BYTES      (OSD_W * OSD_H * 2u) /* 0x96000 */

#define SYS_read          3
#define SYS_write         4
#define SYS_open          5
#define SYS_close         6
#define SYS_clock_gettime 263
#define CLOCK_MONOTONIC   1
#define O_RDONLY          0
#define O_CREAT_APP       0x441

#define LS_LOG_PATH    "/tmp_bt/mods/lut_swipe.log"
#define LS_SUMMON_PATH "/tmp_bt/mods/lut_summon.ptr"

__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_enabled      = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_osd_a        = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_osd_b        = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile int32_t  g_press_x      = 0;
__attribute__((section(".data"), aligned(4), used)) static volatile int32_t  g_press_y      = 0;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_press_valid  = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_last_trig_ms = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_summon_lock  = 0u;

static long sc3(long n, long a, long b, long c) {
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static int iabs(int v) { return v < 0 ? -v : v; }

static uint32_t now_ms(void) {
    struct { uint32_t sec; uint32_t nsec; } ts = { 0u, 0u };
    if (sc3(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&ts, 0) != 0) return 0u;
    /* Approximate nsec/1e6 without division: (nsec >> 20) ~ 0.954 ms */
    return ts.sec * 1000u + (ts.nsec >> 20);
}

static char *put_str(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *put_hex8(char *p, uint32_t v) {
    static const char hx[17] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) *p++ = hx[(v >> (i * 4)) & 0xfu];
    return p;
}

static void ls_log(const char *msg, uint32_t a, uint32_t b) {
    int fd = (int)sc3(SYS_open, (long)LS_LOG_PATH, O_CREAT_APP, 0644);
    if (fd < 0) return;
    char buf[96];
    char *p = put_str(buf, msg);
    *p++ = ' '; p = put_hex8(p, a);
    *p++ = ' '; p = put_hex8(p, b);
    *p++ = '\n';
    sc3(SYS_write, fd, (long)buf, (long)(p - buf));
    sc3(SYS_close, fd, 0, 0);
}

static uint32_t parse_hex(const char *s, int len, int *pos_out) {
    uint32_t v = 0u;
    int i = *pos_out;
    while (i < len) {
        char c = s[i];
        uint32_t d;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else break;
        v = (v << 4) | d;
        i++;
    }
    *pos_out = i;
    return v;
}

static int str_contains(const char *s, int slen, const char *pat, int plen) {
    for (int i = 0; i + plen <= slen; i++) {
        int ok = 1;
        for (int j = 0; j < plen; j++) {
            if (s[i + j] != pat[j]) { ok = 0; break; }
        }
        if (ok) return 1;
    }
    return 0;
}

static uint32_t resolve_libobj_base(void) {
    if (g_libobj_base != 0u) return g_libobj_base;
    int fd = (int)sc3(SYS_open, (long)"/proc/self/maps", O_RDONLY, 0);
    if (fd < 0) return 0u;
    char buf[512], line[256];
    int lpos = 0;
    uint32_t found = 0u;
    for (;;) {
        long n = sc3(SYS_read, fd, (long)buf, sizeof(buf));
        if (n <= 0) break;
        for (long i = 0; i < n; i++) {
            char c = buf[i];
            if (c == '\n') {
                line[lpos] = '\0';
                if (str_contains(line, lpos, "libObj.so", 9)) {
                    int k = 0;
                    uint32_t addr = parse_hex(line, lpos, &k);
                    if (addr != 0u) { found = addr; break; }
                }
                lpos = 0;
            } else if (lpos < (int)sizeof(line) - 1) {
                line[lpos++] = c;
            }
        }
        if (found != 0u) break;
    }
    sc3(SYS_close, fd, 0, 0);
    if (found != 0u) g_libobj_base = found;
    return found;
}

static void find_osd_surfaces(void) {
    if (g_osd_a != 0u && g_osd_b != 0u) return;
    int fd = (int)sc3(SYS_open, (long)"/proc/self/maps", O_RDONLY, 0);
    if (fd < 0) return;
    char buf[512], line[256];
    int lpos = 0;
    uint32_t exact_a = 0u, exact_b = 0u, fb_a = 0u, fb_b = 0u;
    for (;;) {
        long n = sc3(SYS_read, fd, (long)buf, sizeof(buf));
        if (n <= 0) break;
        for (long i = 0; i < n; i++) {
            char c = buf[i];
            if (c == '\n') {
                line[lpos] = '\0';
                if (str_contains(line, lpos, "/dev/stream", 11)) {
                    int k = 0;
                    uint32_t lo = parse_hex(line, lpos, &k);
                    if (k < lpos && line[k] == '-') {
                        k++;
                        uint32_t hi = parse_hex(line, lpos, &k);
                        if (k + 3 < lpos && line[k] == ' ' && line[k + 1] == 'r' && line[k + 2] == 'w' &&
                            (hi - lo) == OSD_BYTES) {
                            if (str_contains(line, lpos, "23a80000", 8)) exact_a = lo;
                            else if (str_contains(line, lpos, "23b16000", 8)) exact_b = lo;
                            else if (fb_a == 0u) fb_a = lo;
                            else if (fb_b == 0u) fb_b = lo;
                        }
                    }
                }
                lpos = 0;
            } else if (lpos < (int)sizeof(line) - 1) {
                line[lpos++] = c;
            }
        }
    }
    sc3(SYS_close, fd, 0, 0);
    g_osd_a = exact_a ? exact_a : fb_a;
    g_osd_b = exact_b ? exact_b : fb_b;
}

static int osd_is_menu_opaque(uint32_t osd_addr) {
    if (!osd_addr) return 0;
    const volatile uint16_t *fb = (const volatile uint16_t *)(uintptr_t)osd_addr;
    int opaque = 0;
    for (uint32_t gy = 0; gy < 4u; gy++) {
        uint32_t y = 130u + gy * 70u;
        for (uint32_t gx = 0; gx < 4u; gx++) {
            uint32_t x = 140u + gx * 90u;
            if ((fb[y * OSD_W + x] & 0x000Fu) >= 13u) opaque++;
        }
    }
    return opaque >= 10;
}

static void summon_stock_lut_wheel(void) {
    if (__sync_lock_test_and_set(&g_summon_lock, 1u)) return;
    uint32_t t = now_ms();
    uint32_t prev = __atomic_load_n(&g_last_trig_ms, __ATOMIC_ACQUIRE);
    if (t == 0u || prev == 0u || (uint32_t)(t - prev) >= 600u) {
        __atomic_store_n(&g_last_trig_ms, t ? t : 1u, __ATOMIC_RELEASE);
        int fd = (int)sc3(SYS_open, (long)LS_SUMMON_PATH, O_RDONLY, 0);
        if (fd >= 0) {
            uint32_t rec[2] = { 0u, 0u };
            long r = sc3(SYS_read, fd, (long)rec, 8);
            sc3(SYS_close, fd, 0, 0);
            if (r == 8 && rec[0] == 0x4c53554du /* "LSUM" */ && (rec[1] & 1u) != 0u) {
                ls_log("LS_SWIPE_SUMMON", (uint32_t)g_press_x, (uint32_t)g_press_y);
                ((void (*)(void))(uintptr_t)rec[1])();
            }
        }
    }
    __sync_lock_release(&g_summon_lock);
}

/* ---------------- libObj.so Hook Trampolines (Zero Relocs!) ---------------- */
static uint32_t primary_widget_system(void) {
    uint32_t base = resolve_libobj_base();
    if (!base) return 0u;
    return ((uint32_t (*)(void))(base + OFF_SYS_GET_INST))();
}

static void get_mouse_pos(uint32_t sys, unsigned mouse, int16_t *px, int16_t *py) {
    uint32_t base = resolve_libobj_base();
    if (!base) { *px = 32767; *py = 32767; return; }
    ((void (*)(uint32_t, unsigned, int16_t *, int16_t *))(base + OFF_GET_POS))(sys, mouse, px, py);
}

__attribute__((used)) uint32_t ls_get_prs_ret(void) {
    uint32_t b = resolve_libobj_base();
    return b ? (b + OFF_PRS_RET) : 0u;
}

__attribute__((used)) uint32_t ls_get_rel_ret(void) {
    uint32_t b = resolve_libobj_base();
    return b ? (b + OFF_REL_RET) : 0u;
}

__attribute__((naked, used)) uint32_t ls_orig_press(void *system, void *message) {
    __asm__ volatile (
        "push {r0, r1, r2, r3, r12, lr}\n"
        "bl ls_get_prs_ret\n"
        "str r0, [sp, #16]\n"
        "pop {r0, r1, r2, r3, r12, lr}\n"
        "push.w {r4, r5, r6, r7, r8, r9, r10, lr}\n"
        "sub sp, #0x20\n"
        "mov.w r9, #0x14\n"
        "movs r2, #1\n"
        "bx r12\n"
    );
}

__attribute__((naked, used)) uint32_t ls_orig_release(void *system, void *message) {
    __asm__ volatile (
        "push {r0, r1, r2, r3, r12, lr}\n"
        "bl ls_get_rel_ret\n"
        "str r0, [sp, #16]\n"
        "pop {r0, r1, r2, r3, r12, lr}\n"
        "push.w {r4, r5, r6, r7, r8, r9, r10, lr}\n"
        "sub sp, #0x20\n"
        "mov.w r8, #0x14\n"
        "movs r2, #1\n"
        "bx r12\n"
    );
}

__attribute__((used)) uint32_t ls_press_hook(void *system, void *message) {
    uint32_t res = ls_orig_press(system, message);
    if (__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE) && system && message &&
        (uint32_t)(uintptr_t)system == primary_widget_system()) {
        unsigned mouse = ((const uint8_t *)message)[0x14];
        if (mouse < 4u) {
            int16_t px = 0, py = 0;
            get_mouse_pos((uint32_t)(uintptr_t)system, mouse, &px, &py);
            if (px != 32767 && py != 32767) {
                g_press_x = px;
                g_press_y = py;
                g_press_valid = 1u;
            }
        }
    }
    return res;
}

__attribute__((used)) uint32_t ls_release_hook(void *system, void *message) {
    uint32_t res = ls_orig_release(system, message);
    if (__atomic_load_n(&g_enabled, __ATOMIC_ACQUIRE) && system && message &&
        (uint32_t)(uintptr_t)system == primary_widget_system()) {
        unsigned mouse = ((const uint8_t *)message)[0x14];
        if (mouse < 4u) {
            int16_t rx = 0, ry = 0;
            get_mouse_pos((uint32_t)(uintptr_t)system, mouse, &rx, &ry);
            int pvalid = (int)g_press_valid;
            int px = (int)g_press_x;
            int py = (int)g_press_y;
            g_press_valid = 0u;
            if (pvalid && rx != 32767 && ry != 32767) {
                int dx = (int)rx - px;
                int dy = (int)ry - py;
                if (px >= 440 && dx <= -45 && iabs(dy) <= 120) {
                    find_osd_surfaces();
                    if (!osd_is_menu_opaque(g_osd_a) && !osd_is_menu_opaque(g_osd_b)) {
                        summon_stock_lut_wheel();
                    }
                }
            }
        }
    }
    return res;
}

__attribute__((used)) void ls_on(int on) {
    (void)on;
    uint32_t base = resolve_libobj_base();
    find_osd_surfaces();
    g_press_valid = 0u;
    __atomic_store_n(&g_enabled, 1u, __ATOMIC_RELEASE);
    ls_log("LS_ON", base, g_osd_a);
}

__attribute__((used)) void ls_off(int on) {
    (void)on;
    __atomic_store_n(&g_enabled, 0u, __ATOMIC_RELEASE);
    g_press_valid = 0u;
    ls_log("LS_OFF", 0u, 0u);
}

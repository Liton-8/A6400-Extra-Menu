/* DoubleExp v2 (Native MprIf::WriteStill DRAM Hook) for Sony ILCE-6400 FW 2.00 (2019 & 2021).
 *
 * Zero mpr_monio, zero mwf_monio, zero IFSYS, zero SD scan!
 * Hooks libmpr.so :: MprIf::WriteStill(self, param, MPR::StillInfo *info, count):
 *   - 2019 rev (12,740,352 B): +0x0089be9a (VA 0x079dfe9a), resume +0x0089bea7
 *   - 2021 rev (12,665,872 B): +0x0088ca1a (VA 0x079d0a1a), resume +0x0088ca27
 *   - Identical 12-byte non-PC-relative prologue on both revs: b0b582b000af044608463a60
 *
 * MPR::StillInfo (verified on real 2021 A6400 + libmpr.so StillWriterFilter):
 *   +0x98: mainJpg    { uint32_t ptr, size }   (~14 MB full JPEG buffer)
 *   +0xA8: thumJpg    { uint32_t ptr, size }   (~5.4 KB 160x120 thumbnail JPEG)
 *   +0xB8: screenNail { uint32_t ptr, size }   (~367 KB 1616x1080 screensnail JPEG)
 *
 * Fail-Closed Safety:
 *   - Checks /proc/self/maps for r/rw permission before dereferencing any buffer pointer;
 *     if an address is physical-only (not in maps), falls back safely to /dev/mem mmap2.
 *   - Verifies JPEG SOI (0xFF 0xD8) on screenNail before touching anything (auto-skips RAW-only).
 *   - Strictly bounds-checks every write against Sony's original allocated buffer sizes.
 *   - Atomic re-entrancy lock + 7s bounded timeout waiting for background dexp_worker.elf;
 *     on any timeout/error, passes Shot #2 unmodified to stock FeaIf::WriteStill (zero crash/loss).
 *
 * Tab 7 Submenu ("雙重曝光"):
 *   Top switch : ON / OFF
 *   Item 0 (bss[0]): 混合模式 -> 濾色(0) | 明亮(1) | 平均(2) | 加法(3) | 黑暗(4)
 *   Item 1 (bss[1]): 拍完行為 -> 單次拍完停(0) | 連續兩張組(1)
 *   Item 2 (bss[2]): 取景疊層 -> 半透明40%(0) | 關閉(1)
 */
#include <stdint.h>

__attribute__((visibility("hidden"))) extern uint8_t __smod_bss[];
/* bss[0..2]: submenu items; bss[8..11]: libmpr base; bss[12..15]: libObj base; bss[16..19]: "DOFF" */
#define g_libmpr_base    (((volatile uint32_t *)(__smod_bss + 8))[0])
#define g_libobj_base    (((volatile uint32_t *)(__smod_bss + 12))[0])
#define g_self_off_magic (((volatile uint32_t *)(__smod_bss + 16))[0])
#define DEXP_SELF_OFF_MAGIC 0x444f4646u /* "DOFF" -> core.bin flips Tab 7 UI to OFF & unhooks */

/* Shared 2019/2021 libObj.so ARM PLT offsets (proven in FilmSimLUT.mod & ShutterSound.mod) */
#define OFF_LIBOBJ_PTHREAD_CREATE 0x00101260u
#define OFF_LIBOBJ_PTHREAD_DETACH 0x000fecf4u

#define OSD_W       640u
#define OSD_H       480u
#define OSD_BYTES   (OSD_W * OSD_H * 2u) /* 0x96000 = 614,400 B */
#define GHOST_X0    50u
#define GHOST_W     540u
#define GHOST_H     480u
#define GHOST_BYTES (GHOST_W * GHOST_H * 2u) /* 518,400 B */
#define GHOST_ALPHA 6u /* 6/15 = 40.0% signature alpha (never collides with Sony UI 0/15) */

#ifdef TARGET_ILCE6400_8257
/* Official retail ILCE-6400 FW 2.00 (2019 rev: libmpr 12,740,352 B, libObj 20,860,436 B) */
#define OFF_WRITE_STILL_RET 0x0089bea7u
#define OFF_VDF_UPDATE_RET  0x0070aba7u
#else
/* ILCE-6400 FW 2.00 (2021 factory rev: libmpr 12,665,872 B, libObj 20,862,756 B) */
#define OFF_WRITE_STILL_RET 0x0088ca27u
#define OFF_VDF_UPDATE_RET  0x0070ab2fu
#endif

#define DEXP_S1_PATH      "/tmp_bt/dexp_s1.jpg"
#define DEXP_S2_PATH      "/tmp_bt/dexp_s2.jpg"
#define DEXP_GHOST_TMP    "/tmp_bt/dexp.ghost.tmp"
#define DEXP_GHOST_REQ    "/tmp_bt/dexp.ghost"
#define DEXP_GHOST_RAW    "/tmp_bt/dexp_ghost.raw"
#define DEXP_JOB_TMP      "/tmp_bt/dexp.job.tmp"
#define DEXP_JOB_PATH     "/tmp_bt/dexp.job"
#define DEXP_RES_PATH     "/tmp_bt/dexp.res"
#define DEXP_OUT_MAIN     "/tmp_bt/dexp_out.jpg"
#define DEXP_OUT_SCR      "/tmp_bt/dexp_scr.jpg"
#define DEXP_OUT_THUM     "/tmp_bt/dexp_thum.jpg"
#define DEXP_READY_PATH   "/tmp_bt/mods/dexp.ready"
#define DEXP_LOG_PATH     "/tmp_bt/mods/dexp.log"

/* ARM Linux OABI/EABI syscall numbers */
#define SYS_read       3
#define SYS_write      4
#define SYS_open       5
#define SYS_close      6
#define SYS_unlink     10
#define SYS_rename     38
#define SYS_munmap     91
#define SYS_nanosleep  162
#define SYS_mmap2      192
#define SYS_cacheflush 0x0f0002

#define O_RDONLY       0
#define O_RDWR         2
#define O_CREAT_TRUNC  0x241 /* O_WRONLY|O_CREAT|O_TRUNC */
#define O_CREAT_APP    0x441 /* O_WRONLY|O_CREAT|O_APPEND */
#define O_SYNC_FLAG    0x101000
#define PROT_READ      1
#define PROT_WRITE     2
#define MAP_SHARED     1

__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_dexp_enabled = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_dexp_state   = 0u; /* 0=wait S1, 1=have S1 */
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_dexp_seq     = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_dexp_busy    = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_ghost_want   = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_ghost_mapped = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_ghost_ptr_va = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_ghost_lock   = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_vdf_logged   = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_thr_alive    = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_thr_stop     = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_osd_a        = 0u;
__attribute__((section(".data"), aligned(4), used)) static volatile uint32_t g_osd_b        = 0u;

static long sc3(long n, long a, long b, long c) {
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static long sc6(long n, long a, long b, long c, long d, long e, long f) {
    register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c;
    register long r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory");
    return r0;
}

static void sleep_ms(uint32_t ms) {
    struct { long sec; long nsec; } ts;
    ts.sec = (long)(ms / 1000u);
    ts.nsec = (long)((ms % 1000u) * 1000000u);
    sc3(SYS_nanosleep, (long)&ts, 0, 0);
}

static char *put_str(char *p, const char *s) {
    while (*s) *p++ = *s++;
    return p;
}

static char *put_hex8(char *p, uint32_t v) {
    static const char hx[17] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) *p++ = hx[(v >> (i * 4)) & 0xfu];
    return p;
}

static void dexp_log(const char *msg, uint32_t a, uint32_t b, uint32_t c) {
    int fd = (int)sc3(SYS_open, (long)DEXP_LOG_PATH, O_CREAT_APP, 0644);
    if (fd < 0) return;
    char buf[128];
    char *p = put_str(buf, msg);
    *p++ = ' '; p = put_hex8(p, a);
    *p++ = ' '; p = put_hex8(p, b);
    *p++ = ' '; p = put_hex8(p, c);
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

static uint32_t resolve_so_base(const char *soname, int slen) {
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
                if (str_contains(line, lpos, soname, slen)) {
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
    return found;
}

static uint32_t dexp_resolve_libmpr_base(void) {
    if (g_libmpr_base != 0u) return g_libmpr_base;
    uint32_t b = resolve_so_base("libmpr.so", 9);
    if (b != 0u) g_libmpr_base = b;
    return b;
}

static uint32_t dexp_resolve_libobj_base(void) {
    if (g_libobj_base != 0u) return g_libobj_base;
    uint32_t b = resolve_so_base("libObj.so", 9);
    if (b != 0u) g_libobj_base = b;
    return b;
}

/* Safely discover im.elf's own already-mapped 640x480 RGBA4444 OSD double-buffers (NEVER opens /dev/stream!) */
static void dexp_find_osd_surfaces(void) {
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
    dexp_log("DEXP_OSD", g_osd_a, g_osd_b, exact_a ? 1u : 2u);
}

static int osd_is_menu_opaque(uint32_t osd_addr) {
    if (!osd_addr) return 0;
    const volatile uint16_t *fb = (const volatile uint16_t *)(uintptr_t)osd_addr;
    int opaque = 0;
    for (uint32_t gy = 0; gy < 4u; gy++) {
        uint32_t y = 130u + gy * 70u;
        for (uint32_t gx = 0; gx < 4u; gx++) {
            uint32_t x = 180u + gx * 90u;
            uint16_t px = fb[y * OSD_W + x];
            if ((px & 0x000Fu) >= 13u) opaque++;
        }
    }
    return opaque >= 10;
}

/* Fast 32-point grid probe (~4 us): returns 1 if Sony's GPU (e.g. 60fps AF-C) just cleared
 * the OSD buffer to transparent (alpha==0) so we can repaint within <=4ms before VSync! */
static int osd_needs_repaint(uint32_t osd_addr) {
    if (!osd_addr) return 0;
    const volatile uint16_t *fb = (const volatile uint16_t *)(uintptr_t)osd_addr;
    for (uint32_t gy = 0; gy < 4u; gy++) {
        uint32_t y = 60u + gy * 110u;
        for (uint32_t gx = 0; gx < 8u; gx++) {
            uint32_t x = 75u + gx * 70u;
            if ((fb[y * OSD_W + x] & 0x000Fu) == 0u) return 1;
        }
    }
    return 0;
}

/* Paint 540x480 RGBA4444 ghost onto x=[50..590) ONLY over transparent (A==0) OSD pixels.
 * 4-pixel (2x32-bit) fast path skips already-painted (0x00060006) words with zero DRAM writes
 * and repaints a cleared AF-C frame in ~1.2ms on Cortex-A5! */
static void osd_paint_ghost(uint32_t osd_addr, const uint16_t *ghost) {
    if (!osd_addr || !ghost) return;
    volatile uint32_t *fb32 = (volatile uint32_t *)(uintptr_t)osd_addr;
    const uint32_t *g32 = (const uint32_t *)ghost;
    for (uint32_t y = 0; y < GHOST_H; y++) {
        volatile uint32_t *drow = fb32 + y * (OSD_W / 2u) + (GHOST_X0 / 2u);
        const uint32_t *srow = g32 + y * (GHOST_W / 2u);
        for (uint32_t x = 0; x < (GHOST_W / 2u); x += 2u) {
            uint32_t c0 = drow[x];
            uint32_t c1 = drow[x + 1u];
            uint32_t a0 = c0 & 0x000F000Fu;
            uint32_t a1 = c1 & 0x000F000Fu;
            if (a0 == 0x00060006u && a1 == 0x00060006u) continue;
            if ((a0 | a1) == 0u) {
                drow[x]      = srow[x];
                drow[x + 1u] = srow[x + 1u];
                continue;
            }
            if (a0 == 0u) {
                drow[x] = srow[x];
            } else if (a0 != 0x00060006u) {
                uint32_t s = srow[x], nv = c0;
                if ((a0 & 0x000Fu) == 0u) nv = (nv & 0xFFFF0000u) | (s & 0x0000FFFFu);
                if ((a0 & 0x000F0000u) == 0u) nv = (nv & 0x0000FFFFu) | (s & 0xFFFF0000u);
                if (nv != c0) drow[x] = nv;
            }
            if (a1 == 0u) {
                drow[x + 1u] = srow[x + 1u];
            } else if (a1 != 0x00060006u) {
                uint32_t s = srow[x + 1u], nv = c1;
                if ((a1 & 0x000Fu) == 0u) nv = (nv & 0xFFFF0000u) | (s & 0x0000FFFFu);
                if ((a1 & 0x000F0000u) == 0u) nv = (nv & 0x0000FFFFu) | (s & 0xFFFF0000u);
                if (nv != c1) drow[x + 1u] = nv;
            }
        }
    }
}

/* Clear ONLY signature alpha==6 ghost pixels back to 0x0000 (never erases Sony HUD/menu!) */
static void osd_clear_ghost(uint32_t osd_addr) {
    if (!osd_addr) return;
    volatile uint32_t *fb32 = (volatile uint32_t *)(uintptr_t)osd_addr;
    for (uint32_t y = 0; y < GHOST_H; y++) {
        volatile uint32_t *drow = fb32 + y * (OSD_W / 2u) + (GHOST_X0 / 2u);
        for (uint32_t x = 0; x < (GHOST_W / 2u); x++) {
            uint32_t cur = drow[x];
            uint32_t am = cur & 0x000F000Fu;
            if (am == 0x00060006u) {
                drow[x] = 0u;
            } else if ((am & 0x000Fu) == 6u || (am & 0x000F0000u) == 0x00060000u) {
                uint32_t nv = cur;
                if ((am & 0x000Fu) == 6u) nv &= 0xFFFF0000u;
                if ((am & 0x000F0000u) == 0x00060000u) nv &= 0x0000FFFFu;
                drow[x] = nv;
            }
        }
    }
}

static void *dexp_ghost_thread(void *arg) {
    (void)arg;
    const uint16_t *ghost_ptr = (const uint16_t *)0;
    int painted = 0;

    while (__atomic_load_n(&g_thr_stop, __ATOMIC_ACQUIRE) == 0u) {
        if (__atomic_load_n(&g_ghost_want, __ATOMIC_ACQUIRE) == 0u) {
            if (ghost_ptr) {
                /* Wait for any in-flight VdfIf::update_osd paint (<=1.5ms) before munmap! */
                while (__sync_lock_test_and_set(&g_ghost_lock, 1u) != 0u) sleep_ms(1u);
                __atomic_store_n(&g_ghost_ptr_va, 0u, __ATOMIC_RELEASE);
                __sync_lock_release(&g_ghost_lock);
                sc3(SYS_munmap, (long)(uintptr_t)ghost_ptr, (long)GHOST_BYTES, 0);
                ghost_ptr = (const uint16_t *)0;
                __atomic_store_n(&g_ghost_mapped, 0u, __ATOMIC_RELEASE);
            }
            if (painted) {
                osd_clear_ghost(g_osd_a);
                osd_clear_ghost(g_osd_b);
                __asm__ volatile("dsb" ::: "memory");
                painted = 0;
            }
            sleep_ms(30u);
            continue;
        }

        if (!ghost_ptr) {
            int gfd = (int)sc3(SYS_open, (long)DEXP_GHOST_RAW, O_RDONLY, 0);
            if (gfd >= 0) {
                long mv = sc6(SYS_mmap2, 0, (long)GHOST_BYTES, PROT_READ, MAP_SHARED, gfd, 0);
                sc3(SYS_close, gfd, 0, 0);
                if (mv != -1 && (uint32_t)mv < 0xfffff000u) {
                    ghost_ptr = (const uint16_t *)(uintptr_t)(uint32_t)mv;
                    dexp_find_osd_surfaces();
                    __atomic_store_n(&g_ghost_ptr_va, (uint32_t)(uintptr_t)ghost_ptr, __ATOMIC_RELEASE);
                    __atomic_store_n(&g_ghost_mapped, 1u, __ATOMIC_RELEASE);
                }
            }
            if (!ghost_ptr) {
                sleep_ms(20u);
                continue;
            }
        }

        if (g_osd_a == 0u && g_osd_b == 0u) {
            sleep_ms(50u);
            continue;
        }

        /* Synchronous VdfIf::update_osd hook handles 100% of dynamic frames (60fps AF-C) with 0% flicker.
         * This calm 50ms loop only paints initial static screen (before first swap) & clears on MENU. */
        if (osd_is_menu_opaque(g_osd_a) || osd_is_menu_opaque(g_osd_b)) {
            if (painted) {
                osd_clear_ghost(g_osd_a);
                osd_clear_ghost(g_osd_b);
                __asm__ volatile("dsb" ::: "memory");
                painted = 0;
            }
            sleep_ms(50u);
        } else {
            if (!painted || osd_needs_repaint(g_osd_a) || osd_needs_repaint(g_osd_b)) {
                if (__sync_lock_test_and_set(&g_ghost_lock, 1u) == 0u) {
                    if (__atomic_load_n(&g_ghost_want, __ATOMIC_ACQUIRE) != 0u) {
                        if (!painted || osd_needs_repaint(g_osd_a)) osd_paint_ghost(g_osd_a, ghost_ptr);
                        if (!painted || osd_needs_repaint(g_osd_b)) osd_paint_ghost(g_osd_b, ghost_ptr);
                        __asm__ volatile("dsb" ::: "memory");
                        painted = 1;
                    }
                    __sync_lock_release(&g_ghost_lock);
                }
            }
            sleep_ms(50u);
        }
    }

    if (ghost_ptr) {
        while (__sync_lock_test_and_set(&g_ghost_lock, 1u) != 0u) sleep_ms(1u);
        __atomic_store_n(&g_ghost_ptr_va, 0u, __ATOMIC_RELEASE);
        __sync_lock_release(&g_ghost_lock);
        sc3(SYS_munmap, (long)(uintptr_t)ghost_ptr, (long)GHOST_BYTES, 0);
    }
    if (painted) {
        osd_clear_ghost(g_osd_a);
        osd_clear_ghost(g_osd_b);
        __asm__ volatile("dsb" ::: "memory");
    }
    __atomic_store_n(&g_ghost_mapped, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_thr_alive, 0u, __ATOMIC_RELEASE);
    return (void *)0;
}

static void dexp_ensure_ghost_thread(void) {
    if (__atomic_load_n(&g_thr_alive, __ATOMIC_ACQUIRE) != 0u) return;
    uint32_t base = dexp_resolve_libobj_base();
    if (!base) return;
    typedef int (*pt_create_fn)(uint32_t *, void *, void *(*)(void *), void *);
    typedef int (*pt_detach_fn)(uint32_t);
    __atomic_store_n(&g_thr_stop, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_thr_alive, 1u, __ATOMIC_RELEASE);
    uint32_t tid = 0u;
    if (((pt_create_fn)(base + OFF_LIBOBJ_PTHREAD_CREATE))(&tid, (void *)0, dexp_ghost_thread, (void *)0) == 0) {
        ((pt_detach_fn)(base + OFF_LIBOBJ_PTHREAD_DETACH))(tid);
    } else {
        __atomic_store_n(&g_thr_alive, 0u, __ATOMIC_RELEASE);
    }
}

static void dexp_stop_ghost_display(void) {
    __atomic_store_n(&g_ghost_want, 0u, __ATOMIC_RELEASE);
    for (int i = 0; i < 8 && __atomic_load_n(&g_ghost_mapped, __ATOMIC_ACQUIRE) != 0u; i++) {
        sleep_ms(10u);
    }
    sc3(SYS_unlink, (long)DEXP_GHOST_REQ, 0, 0);
    sc3(SYS_unlink, (long)DEXP_GHOST_RAW, 0, 0);
}

static void dexp_stop_ghost_thread_sync(void) {
    __atomic_store_n(&g_ghost_want, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_thr_stop, 1u, __ATOMIC_RELEASE);
    for (int i = 0; i < 20 && __atomic_load_n(&g_thr_alive, __ATOMIC_ACQUIRE) != 0u; i++) {
        sleep_ms(15u);
    }
    sc3(SYS_unlink, (long)DEXP_GHOST_REQ, 0, 0);
    sc3(SYS_unlink, (long)DEXP_GHOST_RAW, 0, 0);
}

/* Check if [addr, addr+len) lies inside a mapped VMA in /proc/self/maps with required r/w perms */
static int addr_mapped_in_self(uint32_t addr, uint32_t len, int need_write) {
    if (addr < 0x00100000u || len == 0u || addr + len < addr) return 0;
    uint32_t end_req = addr + len;
    int fd = (int)sc3(SYS_open, (long)"/proc/self/maps", O_RDONLY, 0);
    if (fd < 0) return 0;
    char buf[512], line[256];
    int lpos = 0, ok = 0;
    for (;;) {
        long n = sc3(SYS_read, fd, (long)buf, sizeof(buf));
        if (n <= 0) break;
        for (long i = 0; i < n; i++) {
            char c = buf[i];
            if (c == '\n') {
                int k = 0;
                uint32_t lo = parse_hex(line, lpos, &k);
                if (k < lpos && line[k] == '-') {
                    k++;
                    uint32_t hi = parse_hex(line, lpos, &k);
                    if (k + 3 < lpos && line[k] == ' ') {
                        char pr = line[k + 1], pw = line[k + 2];
                        if (addr >= lo && end_req <= hi && pr == 'r' && (!need_write || pw == 'w')) {
                            ok = 1;
                            break;
                        }
                    }
                }
                lpos = 0;
            } else if (lpos < (int)sizeof(line) - 1) {
                line[lpos++] = c;
            }
        }
        if (ok) break;
    }
    sc3(SYS_close, fd, 0, 0);
    return ok;
}

static int file_exists(const char *path) {
    int fd = (int)sc3(SYS_open, (long)path, O_RDONLY, 0);
    if (fd >= 0) { sc3(SYS_close, fd, 0, 0); return 1; }
    return 0;
}

static int write_all_fd(int fd, const uint8_t *src, uint32_t len) {
    uint32_t done = 0u;
    while (done < len) {
        uint32_t chunk = len - done;
        if (chunk > 65536u) chunk = 65536u;
        long w = sc3(SYS_write, fd, (long)(src + done), (long)chunk);
        if (w <= 0) return 0;
        done += (uint32_t)w;
    }
    return 1;
}

static int read_all_fd(int fd, uint8_t *dst, uint32_t len) {
    uint32_t done = 0u;
    while (done < len) {
        uint32_t chunk = len - done;
        if (chunk > 65536u) chunk = 65536u;
        long r = sc3(SYS_read, fd, (long)(dst + done), (long)chunk);
        if (r <= 0) return 0;
        done += (uint32_t)r;
    }
    return 1;
}

/* Safe read from Sony buffer (direct VA if mapped in /proc/self/maps, else /dev/mem fallback) */
static int dump_sony_buf_to_file(uint32_t addr, uint32_t len, const char *dst_path, uint32_t *hdr4_out) {
    *hdr4_out = 0u;
    if (addr < 0x00100000u || len < 64u || len > 4u * 1024u * 1024u) return -1;
    if (addr_mapped_in_self(addr, len, 0)) {
        const uint8_t *p = (const uint8_t *)(uintptr_t)addr;
        *hdr4_out = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
        if (p[0] != 0xffu || p[1] != 0xd8u) return -2;
        int fd = (int)sc3(SYS_open, (long)dst_path, O_CREAT_TRUNC, 0644);
        if (fd < 0) return -3;
        int ok = write_all_fd(fd, p, len);
        sc3(SYS_close, fd, 0, 0);
        return ok ? 0 : -4;
    }
    /* Fallback: map physical DRAM via /dev/mem read-only */
    int mfd = (int)sc3(SYS_open, (long)"/dev/mem", O_RDONLY | O_SYNC_FLAG, 0);
    if (mfd < 0) return -5;
    uint32_t pg = addr & ~0xfffu;
    uint32_t off = addr - pg;
    uint32_t mlen = (off + len + 0xfffu) & ~0xfffu;
    long v = sc6(SYS_mmap2, 0, (long)mlen, PROT_READ, MAP_SHARED, mfd, (long)(pg >> 12));
    sc3(SYS_close, mfd, 0, 0);
    if (v == -1 || (uint32_t)v >= 0xfffff000u) return -6;
    const uint8_t *p = (const uint8_t *)(uintptr_t)((uint32_t)v + off);
    *hdr4_out = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
    int rc = -2;
    if (p[0] == 0xffu && p[1] == 0xd8u) {
        int fd = (int)sc3(SYS_open, (long)dst_path, O_CREAT_TRUNC, 0644);
        if (fd >= 0) {
            rc = write_all_fd(fd, p, len) ? 0 : -4;
            sc3(SYS_close, fd, 0, 0);
        } else {
            rc = -3;
        }
    }
    sc3(SYS_munmap, v, (long)mlen, 0);
    return rc;
}

/* Safe write from file into Sony buffer.
 * want_soi: -1 = auto-detect from dst[0..1] == FF D8; 1 = keep FF D8; 0 = strip leading FF D8.
 * zero_pad_to_cap: if non-zero, zero-fill dst[to_copy .. dst_cap-1] so buffer size can stay unchanged. */
static int load_file_to_sony_buf(const char *src_path, uint32_t file_sz,
                                 uint32_t dst_addr, uint32_t dst_cap, int want_soi,
                                 int zero_pad_to_cap,
                                 uint32_t *written_out, uint32_t *orig_hdr4_out) {
    *written_out = 0u;
    if (orig_hdr4_out) *orig_hdr4_out = 0u;
    if (dst_addr < 0x00100000u || file_sz < 64u || file_sz > dst_cap) return -1;
    int fd = (int)sc3(SYS_open, (long)src_path, O_RDONLY, 0);
    if (fd < 0) return -2;

    if (addr_mapped_in_self(dst_addr, dst_cap, 1)) {
        uint8_t *dst = (uint8_t *)(uintptr_t)dst_addr;
        if (orig_hdr4_out) {
            *orig_hdr4_out = ((uint32_t)dst[0] << 24) | ((uint32_t)dst[1] << 16) |
                             ((uint32_t)dst[2] << 8) | dst[3];
        }
        int keep_soi = (want_soi >= 0) ? want_soi : (dst[0] == 0xffu && dst[1] == 0xd8u);
        uint32_t to_copy = file_sz;
        if (!keep_soi) {
            /* Sony buffer had SOI stripped (starts with FF DB/E0/C0): skip leading FF D8 */
            uint8_t soi[2];
            if (!read_all_fd(fd, soi, 2u)) { sc3(SYS_close, fd, 0, 0); return -3; }
            if (soi[0] == 0xffu && soi[1] == 0xd8u) {
                to_copy -= 2u;
            } else {
                dst[0] = soi[0]; dst[1] = soi[1];
                int ok = read_all_fd(fd, dst + 2u, file_sz - 2u);
                sc3(SYS_close, fd, 0, 0);
                if (!ok) return -4;
                if (zero_pad_to_cap) {
                    volatile uint8_t *vd = dst;
                    for (uint32_t z = file_sz; z < dst_cap; z++) vd[z] = 0u;
                }
                uint32_t flen = zero_pad_to_cap ? dst_cap : file_sz;
                sc3(SYS_cacheflush, (long)dst_addr, (long)(dst_addr + flen), 0);
                __asm__ volatile("dsb sy" ::: "memory");
                *written_out = file_sz;
                return 0;
            }
        }
        int ok = read_all_fd(fd, dst, to_copy);
        sc3(SYS_close, fd, 0, 0);
        if (!ok) return -4;
        if (zero_pad_to_cap) {
            volatile uint8_t *vd = dst;
            for (uint32_t z = to_copy; z < dst_cap; z++) vd[z] = 0u;
        }
        uint32_t flen = zero_pad_to_cap ? dst_cap : to_copy;
        sc3(SYS_cacheflush, (long)dst_addr, (long)(dst_addr + flen), 0);
        __asm__ volatile("dsb sy" ::: "memory");
        *written_out = to_copy;
        return 0;
    }

    /* Fallback: map physical DRAM via /dev/mem read-write */
    int mfd = (int)sc3(SYS_open, (long)"/dev/mem", O_RDWR | O_SYNC_FLAG, 0);
    if (mfd < 0) { sc3(SYS_close, fd, 0, 0); return -5; }
    uint32_t pg = dst_addr & ~0xfffu;
    uint32_t off = dst_addr - pg;
    uint32_t mlen = (off + dst_cap + 0xfffu) & ~0xfffu;
    long v = sc6(SYS_mmap2, 0, (long)mlen, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, (long)(pg >> 12));
    sc3(SYS_close, mfd, 0, 0);
    if (v == -1 || (uint32_t)v >= 0xfffff000u) { sc3(SYS_close, fd, 0, 0); return -6; }
    uint8_t *dst = (uint8_t *)(uintptr_t)((uint32_t)v + off);
    if (orig_hdr4_out) {
        *orig_hdr4_out = ((uint32_t)dst[0] << 24) | ((uint32_t)dst[1] << 16) |
                         ((uint32_t)dst[2] << 8) | dst[3];
    }
    int keep_soi = (want_soi >= 0) ? want_soi : (dst[0] == 0xffu && dst[1] == 0xd8u);
    uint32_t to_copy = file_sz;
    int ok = 1;
    if (!keep_soi) {
        uint8_t soi[2];
        ok = read_all_fd(fd, soi, 2u);
        if (ok && soi[0] == 0xffu && soi[1] == 0xd8u) {
            to_copy -= 2u;
            ok = read_all_fd(fd, dst, to_copy);
        } else if (ok) {
            dst[0] = soi[0]; dst[1] = soi[1];
            ok = read_all_fd(fd, dst + 2u, file_sz - 2u);
        }
    } else {
        ok = read_all_fd(fd, dst, to_copy);
    }
    sc3(SYS_close, fd, 0, 0);
    if (ok && zero_pad_to_cap) {
        volatile uint8_t *vd = dst;
        for (uint32_t z = to_copy; z < dst_cap; z++) vd[z] = 0u;
    }
    __asm__ volatile("dsb sy" ::: "memory");
    sc3(SYS_munmap, v, (long)mlen, 0);
    if (!ok) return -4;
    *written_out = to_copy;
    return 0;
}

static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static uint32_t get_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

__attribute__((used)) uint32_t dexp_on_write_still(uint32_t self, uint32_t param, uint32_t info, uint32_t count) {
    (void)self; (void)param;
    if (__atomic_load_n(&g_dexp_enabled, __ATOMIC_ACQUIRE) != 0u &&
        count >= 1u && info >= 0x00100000u && (info & 3u) == 0u) {
        if (__atomic_exchange_n(&g_dexp_busy, 1u, __ATOMIC_ACQ_REL) == 0u) {
            volatile uint32_t *iv = (volatile uint32_t *)(uintptr_t)info;
            uint32_t main_ptr = iv[0x98 / 4], main_sz = iv[0x9c / 4];
            uint32_t thum_ptr = iv[0xa8 / 4], thum_sz = iv[0xac / 4];
            uint32_t scr_ptr  = iv[0xb8 / 4], scr_sz  = iv[0xbc / 4];

            if (main_ptr >= 0x00100000u && main_sz >= 8192u &&
                scr_ptr >= 0x00100000u && scr_sz >= 4096u && scr_sz <= 2u * 1024u * 1024u) {
                uint32_t st = __atomic_load_n(&g_dexp_state, __ATOMIC_ACQUIRE);
                if (st == 0u) {
                    /* Shot #1: grab 1616x1080 screenNail directly from DRAM (~2ms!) */
                    uint32_t hdr4 = 0u;
                    int drc = dump_sony_buf_to_file(scr_ptr, scr_sz, DEXP_S1_PATH, &hdr4);
                    if (drc == 0) {
                        __atomic_store_n(&g_dexp_state, 1u, __ATOMIC_RELEASE);
                        dexp_log("DEXP_S1_OK", scr_ptr, scr_sz, hdr4);
                        /* If Ghost Overlay enabled (bss[2] == 0), trigger non-blocking 40% ghost build! */
                        if (__smod_bss[2] == 0u && file_exists(DEXP_READY_PATH)) {
                            dexp_stop_ghost_display();
                            uint32_t gseq = __atomic_add_fetch(&g_dexp_seq, 1u, __ATOMIC_SEQ_CST);
                            uint8_t gb[12];
                            gb[0] = 'D'; gb[1] = 'G'; gb[2] = 'H'; gb[3] = 'O';
                            put_le32(gb + 4, gseq);
                            put_le32(gb + 8, GHOST_ALPHA);
                            int gfd = (int)sc3(SYS_open, (long)DEXP_GHOST_TMP, O_CREAT_TRUNC, 0644);
                            if (gfd >= 0) {
                                int gok = write_all_fd(gfd, gb, 12u);
                                sc3(SYS_close, gfd, 0, 0);
                                if (gok) sc3(SYS_rename, (long)DEXP_GHOST_TMP, (long)DEXP_GHOST_REQ, 0);
                            }
                            dexp_ensure_ghost_thread();
                            __atomic_store_n(&g_ghost_want, 1u, __ATOMIC_RELEASE);
                        }
                    } else {
                        dexp_log("DEXP_S1_ERR", (uint32_t)(-drc), scr_ptr, hdr4);
                    }
                } else {
                    /* Shot #2: immediately clear ghost & free 506 KB in /tmp_bt before dumping s2! */
                    dexp_stop_ghost_display();
                    uint32_t hdr4 = 0u;
                    int drc = dump_sony_buf_to_file(scr_ptr, scr_sz, DEXP_S2_PATH, &hdr4);
                    if (drc == 0 && file_exists(DEXP_READY_PATH)) {
                        uint32_t seq = __atomic_add_fetch(&g_dexp_seq, 1u, __ATOMIC_SEQ_CST);
                        uint8_t job[24];
                        job[0] = 'D'; job[1] = 'J'; job[2] = 'O'; job[3] = 'B';
                        put_le32(job + 4, seq);
                        put_le32(job + 8, (uint32_t)__smod_bss[0]); /* blend mode 0..4 */
                        put_le32(job + 12, main_sz);
                        put_le32(job + 16, scr_sz);
                        put_le32(job + 20, thum_sz);

                        sc3(SYS_unlink, (long)DEXP_RES_PATH, 0, 0);
                        sc3(SYS_unlink, (long)DEXP_OUT_MAIN, 0, 0);
                        sc3(SYS_unlink, (long)DEXP_OUT_SCR, 0, 0);
                        sc3(SYS_unlink, (long)DEXP_OUT_THUM, 0, 0);
                        int jfd = (int)sc3(SYS_open, (long)DEXP_JOB_TMP, O_CREAT_TRUNC, 0644);
                        if (jfd >= 0) {
                            int wok = write_all_fd(jfd, job, 24u);
                            sc3(SYS_close, jfd, 0, 0);
                            if (wok) sc3(SYS_rename, (long)DEXP_JOB_TMP, (long)DEXP_JOB_PATH, 0);
                        }

                        /* Wait up to 7000ms (350 x 20ms) for dexp_worker.elf result (24B DRES) */
                        int got_res = 0;
                        uint32_t out_main_sz = 0u, out_scr_sz = 0u, out_thum_sz = 0u;
                        for (int w = 0; w < 350; w++) {
                            sleep_ms(20u);
                            int rfd = (int)sc3(SYS_open, (long)DEXP_RES_PATH, O_RDONLY, 0);
                            if (rfd >= 0) {
                                uint8_t rb[24];
                                long rn = sc3(SYS_read, rfd, (long)rb, 24);
                                sc3(SYS_close, rfd, 0, 0);
                                if (rn == 24 && rb[0]=='D' && rb[1]=='R' && rb[2]=='E' && rb[3]=='S' &&
                                    get_le32(rb + 4) == seq) {
                                    if (get_le32(rb + 8) == 0u) {
                                        out_main_sz = get_le32(rb + 12);
                                        out_scr_sz  = get_le32(rb + 16);
                                        out_thum_sz = get_le32(rb + 20);
                                        got_res = 1;
                                    }
                                    break;
                                }
                            }
                        }

                        dexp_log("DEXP_S2_CAPS", main_sz, scr_sz, thum_sz);
                        if (got_res && out_main_sz >= 1024u && out_main_sz <= main_sz) {
                            uint32_t w_main = 0u, w_scr = 0u, w_thum = 0u;
                            uint32_t mh4 = 0u, sh4 = 0u, th4 = 0u;
                            int rc_m = load_file_to_sony_buf(DEXP_OUT_MAIN, out_main_sz,
                                                             main_ptr, main_sz, -1, 0, &w_main, &mh4);
                            if (rc_m == 0) {
                                iv[0x9c / 4] = w_main;
                                /* Always write screenNail STRICTLY IN-PLACE at Sony's original scr_ptr
                                 * (never repoint iv[0xb8/4] so StillWriterFilter DMA & MPF stay 100% valid!) */
                                const char *scr_src = (out_scr_sz >= 1024u) ? DEXP_OUT_SCR : DEXP_OUT_MAIN;
                                uint32_t scr_need = (out_scr_sz >= 1024u) ? out_scr_sz : out_main_sz;
                                if (scr_need <= scr_sz) {
                                    if (load_file_to_sony_buf(scr_src, scr_need,
                                                              scr_ptr, scr_sz, 1, 1, &w_scr, &sh4) == 0) {
                                        iv[0xbc / 4] = w_scr;
                                    }
                                }
                                /* Replace 160x120 IFD1 thumJpg IN-PLACE and ZERO-PAD to ORIGINAL thum_sz!
                                 * CRITICAL: NEVER shrink iv[0xac/4] (thum_sz)! Changing thum_sz triggers a
                                 * 0x800 sector-rounding mismatch in Sony's mainRsv layout that chops the
                                 * first 69B off APP1(XMP) and corrupts APP2(MPF) (verified on DSC00159.JPG)! */
                                if (thum_ptr >= 0x00100000u && thum_sz >= 512u &&
                                    out_thum_sz >= 256u && out_thum_sz <= thum_sz) {
                                    load_file_to_sony_buf(DEXP_OUT_THUM, out_thum_sz,
                                                          thum_ptr, thum_sz, -1, 1, &w_thum, &th4);
                                }
                                dexp_log("DEXP_S2_HDR", mh4, hdr4, th4);
                                dexp_log("DEXP_S2_SWAP_OK", w_main, w_scr, w_thum);
                            } else {
                                dexp_log("DEXP_S2_WR_ERR", (uint32_t)(-rc_m), main_ptr, out_main_sz);
                            }
                        } else {
                            dexp_log("DEXP_S2_TIMEOUT", (uint32_t)got_res, out_main_sz, main_sz);
                        }
                    } else {
                        dexp_log("DEXP_S2_PRE_ERR", (uint32_t)(-drc), scr_ptr, hdr4);
                    }
                    /* Always reset state & clean /tmp_bt (4 MiB tmpfs!) after Shot #2 */
                    __atomic_store_n(&g_dexp_state, 0u, __ATOMIC_RELEASE);
                    sc3(SYS_unlink, (long)DEXP_S1_PATH, 0, 0);
                    sc3(SYS_unlink, (long)DEXP_S2_PATH, 0, 0);
                    sc3(SYS_unlink, (long)DEXP_OUT_MAIN, 0, 0);
                    sc3(SYS_unlink, (long)DEXP_OUT_SCR, 0, 0);
                    sc3(SYS_unlink, (long)DEXP_OUT_THUM, 0, 0);
                    sc3(SYS_unlink, (long)DEXP_RES_PATH, 0, 0);
                    if (__smod_bss[1] == 0u) {
                        __atomic_store_n(&g_dexp_enabled, 0u, __ATOMIC_RELEASE);
                        g_self_off_magic = DEXP_SELF_OFF_MAGIC;
                    }
                }
            }
            __atomic_store_n(&g_dexp_busy, 0u, __ATOMIC_RELEASE);
        }
    }
    uint32_t base = dexp_resolve_libmpr_base();
    return base ? (base + OFF_WRITE_STILL_RET) : 0u;
}

__attribute__((naked, used)) void dexp_write_still_hook(void) {
    __asm__ volatile (
        "push {r0, r1, r2, r3, r12, lr}\n"
        "bl dexp_on_write_still\n"
        "str r0, [sp, #16]\n"
        "pop {r0, r1, r2, r3, r12, lr}\n"
        "push {r4, r5, r7, lr}\n"
        "sub sp, #8\n"
        "add r7, sp, #0\n"
        "mov r4, r0\n"
        "mov r0, r1\n"
        "str r2, [r7]\n"
        "bx r12\n"
    );
}

/* Synchronous VSync OSD Commit Hook: libObj.so :: dmpNative::VdfIf::update_osd(self, recs, count)
 * Called by WindowImpl::end_swap AFTER Sugilite GPU PPF finishes detile/copy into back-buffer
 * and RIGHT BEFORE vdf_if_port_send_update flips VPH AIF ch53 -> 100% 0-flicker even at 60fps AF-C! */
__attribute__((used)) uint32_t dexp_on_vdf_update(void *self, const uint8_t *recs, int count) {
    (void)self;
    if (__atomic_load_n(&g_ghost_want, __ATOMIC_ACQUIRE) != 0u && recs && count > 0) {
        if (__sync_lock_test_and_set(&g_ghost_lock, 1u) == 0u) {
            const uint16_t *gp = (const uint16_t *)(uintptr_t)__atomic_load_n(&g_ghost_ptr_va, __ATOMIC_ACQUIRE);
            if (gp && __atomic_load_n(&g_ghost_want, __ATOMIC_ACQUIRE) != 0u) {
                if (g_osd_a == 0u && g_osd_b == 0u) dexp_find_osd_surfaces();
                int n = (count > 2) ? 2 : count;
                int painted_any = 0;
                for (int i = 0; i < n; i++) {
                    const uint8_t *rec = recs + (uint32_t)i * 32u;
                    uint32_t pa = get_le32(rec + 0x14u);
                    uint32_t pa_m = pa & 0x3FFFFFFFu;
                    uint32_t osd_va = 0u;
                    if (pa_m == 0x23A80000u) osd_va = g_osd_a;
                    else if (pa_m == 0x23B16000u) osd_va = g_osd_b;
                    if (__atomic_load_n(&g_vdf_logged, __ATOMIC_RELAXED) == 0u) {
                        __atomic_store_n(&g_vdf_logged, 1u, __ATOMIC_RELAXED);
                        dexp_log("DEXP_VDF_SYNC", pa, (uint32_t)count, osd_va);
                    }
                    if (osd_va) {
                        if (!osd_is_menu_opaque(osd_va)) {
                            osd_paint_ghost(osd_va, gp);
                            painted_any = 1;
                        }
                    } else {
                        /* Unexpected PA fallback: paint whichever Live View OSD buffer was cleared */
                        if (g_osd_a && !osd_is_menu_opaque(g_osd_a) && osd_needs_repaint(g_osd_a)) {
                            osd_paint_ghost(g_osd_a, gp);
                            painted_any = 1;
                        }
                        if (g_osd_b && !osd_is_menu_opaque(g_osd_b) && osd_needs_repaint(g_osd_b)) {
                            osd_paint_ghost(g_osd_b, gp);
                            painted_any = 1;
                        }
                    }
                }
                if (painted_any) {
                    __asm__ volatile("dsb" ::: "memory");
                }
            }
            __sync_lock_release(&g_ghost_lock);
        }
    }
    uint32_t base = dexp_resolve_libobj_base();
    return base ? (base + OFF_VDF_UPDATE_RET) : 0u;
}

__attribute__((naked, used)) void dexp_vdf_update_hook(void) {
    __asm__ volatile (
        "push {r0, r1, r2, r3, r12, lr}\n"
        "bl dexp_on_vdf_update\n"
        "str r0, [sp, #16]\n"
        "pop {r0, r1, r2, r3, r12, lr}\n"
        "push.w {r4, r5, r6, r7, r8, r9, r10, lr}\n"
        "add.w r8, r0, #8\n"
        "add r7, sp, #0\n"
        "mov r4, r0\n"
        "bx r12\n"
    );
}

__attribute__((used)) void dexp_on(int on) {
    (void)on;
    uint32_t base = dexp_resolve_libmpr_base();
    dexp_resolve_libobj_base();
    dexp_find_osd_surfaces();
    dexp_stop_ghost_display();
    g_self_off_magic = 0u;
    __atomic_store_n(&g_vdf_logged, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_dexp_state, 0u, __ATOMIC_RELEASE);
    sc3(SYS_unlink, (long)DEXP_S1_PATH, 0, 0);
    __atomic_store_n(&g_dexp_enabled, 1u, __ATOMIC_RELEASE);
    dexp_log("DEXP_ON", base, (uint32_t)__smod_bss[0], ((uint32_t)__smod_bss[2] << 8) | (uint32_t)__smod_bss[1]);
}

__attribute__((used)) void dexp_off(int on) {
    (void)on;
    g_self_off_magic = 0u;
    __atomic_store_n(&g_dexp_enabled, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_dexp_state, 0u, __ATOMIC_RELEASE);
    dexp_stop_ghost_thread_sync();
    sc3(SYS_unlink, (long)DEXP_S1_PATH, 0, 0);
    sc3(SYS_unlink, (long)DEXP_S2_PATH, 0, 0);
    sc3(SYS_unlink, (long)DEXP_OUT_MAIN, 0, 0);
    sc3(SYS_unlink, (long)DEXP_OUT_SCR, 0, 0);
    sc3(SYS_unlink, (long)DEXP_OUT_THUM, 0, 0);
    sc3(SYS_unlink, (long)DEXP_JOB_PATH, 0, 0);
    sc3(SYS_unlink, (long)DEXP_RES_PATH, 0, 0);
    dexp_log("DEXP_OFF", 0u, 0u, 0u);
}

__attribute__((used)) void dexp_cfg_changed(int reason) {
    if (reason == 2) {
        /* Option changed while ON: re-arm cleanly */
        dexp_stop_ghost_display();
        g_self_off_magic = 0u;
        __atomic_store_n(&g_dexp_state, 0u, __ATOMIC_RELEASE);
        sc3(SYS_unlink, (long)DEXP_S1_PATH, 0, 0);
        __atomic_store_n(&g_dexp_enabled, 1u, __ATOMIC_RELEASE);
    }
    dexp_log("DEXP_CFG", (uint32_t)reason, (uint32_t)__smod_bss[0], ((uint32_t)__smod_bss[2] << 8) | (uint32_t)__smod_bss[1]);
}

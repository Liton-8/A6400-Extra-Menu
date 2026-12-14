/* dexp_worker: Native MprIf::WriteStill DRAM Double Exposure daemon for Sony ILCE-6400 FW 2.00.
 *
 * Zero mpr_monio, zero mwf_monio, zero IFSYS, zero SD card scan, zero mount()!
 *
 * Modes:
 *   1. Camera background daemon (launched by bootstrap-local.sh):
 *        dexp_worker [--dir <DIR>] --daemon
 *   2. Host automated IPC single-shot test:
 *        dexp_worker --dir <DIR> --ipc-once
 *   3. Standalone CLI blend test:
 *        dexp_worker --blend screen|lighten|average|add|darken IN1.JPG IN2.JPG OUT.JPG [THUM_OUT.JPG]
 *
 * Binary IPC Protocol (matches double_exp.c):
 *   Ghost Trigger (<work_dir>/dexp.ghost, 12 B LE, non-blocking after Shot #1):
 *     "DGHO" | uint32 seq | uint32 alpha_nibble (default 6 = 40% opacity)
 *   Ghost Output (<work_dir>/dexp_ghost.raw, 540x480x2 = 518,400 B RGBA4444 LE, atomic rename):
 *     Matches A6400 3:2 Live View region x=[50..590), y=[0..480) on 640x480 OSD double-buffers.
 *   Job (<work_dir>/dexp.job, 24 B LE):
 *     "DJOB" | uint32 seq | uint32 mode (0..4) | uint32 main_cap | uint32 scr_cap | uint32 thum_cap
 *   Inputs:
 *     <work_dir>/dexp_s1.jpg, <work_dir>/dexp_s2.jpg (Sony 1616x1080 screenNails from DRAM)
 *   Outputs (Baseline DCT SOF0 + YUV 4:2:2 H2V1, standard Annex K tables, pure DCF SOI+DQT):
 *     <work_dir>/dexp_out.jpg  (mainJpg, crisp Q=92, sized <= main_cap)
 *     <work_dir>/dexp_scr.jpg  (optional screenNail if distinct from mainJpg, strictly <= scr_cap + preserved APP1)
 *     <work_dir>/dexp_thum.jpg (160x120 4:3 letterboxed IFD1 thumbnail, sized <= thum_cap)
 *   Result (<work_dir>/dexp.res, 24 B LE, written atomically via rename):
 *     "DRES" | uint32 seq | uint32 status (0=ok) | uint32 out_main_sz | uint32 out_scr_sz | uint32 out_thum_sz
 */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
extern "C" int rename(const char *, const char *);

#include "picojpeg.h"
#include "jpge.h"

#ifndef __APPLE__
void operator delete(void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }
extern "C" void __cxa_pure_virtual(void) { _exit(93); }
#endif

/* Zero-stdio string builder (saves ~22 KB of musl vfprintf/fmt_fp) */
struct sbuf {
    char *p;
    size_t len, cap;
    sbuf(char *buf, size_t c) : p(buf), len(0), cap(c) { if (cap) p[0] = '\0'; }
    void puts(const char *s) {
        if (!s || !cap) return;
        while (*s && len + 1 < cap) p[len++] = *s++;
        p[len] = '\0';
    }
    void putc(char c) {
        if (cap && len + 1 < cap) { p[len++] = c; p[len] = '\0'; }
    }
    void putu(uint32_t v) {
        char tmp[12];
        int n = 0;
        do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v);
        while (n > 0) putc(tmp[--n]);
    }
    void puti(int32_t v) {
        if (v < 0) { putc('-'); putu((uint32_t)(-(int64_t)v)); }
        else putu((uint32_t)v);
    }
};

static void write_fd_str(int fd, const char *s) {
    size_t n = strlen(s);
    ssize_t w = write(fd, s, n);
    (void)w;
}

#define MAX_INPUT_BYTES  (4u * 1024u * 1024u)
#define MAX_OUT_BUF      (2u * 1024u * 1024u)
#define MAX_THUM_BUF     (32u * 1024u)
#define MAX_RGB_BYTES    (12u * 1024u * 1024u)

enum BlendMode {
    BLEND_SCREEN  = 0,
    BLEND_LIGHTEN = 1,
    BLEND_AVERAGE = 2,
    BLEND_ADD     = 3,
    BLEND_DARKEN  = 4
};

struct Paths {
    char s1[256];
    char s2[256];
    char ghost_req[256];
    char ghost_tmp[256];
    char ghost_raw[256];
    char job[256];
    char res_tmp[256];
    char res[256];
    char out_tmp[256];
    char out_main[256];
    char scr_tmp[256];
    char out_scr[256];
    char thum_tmp[256];
    char out_thum[256];
    char ready[256];
    char log[256];
    char pid[256];
};

static Paths g_paths;
static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static void join_path(char *dst, size_t cap, const char *dir, const char *name) {
    sbuf sb(dst, cap);
    sb.puts(dir);
    if (sb.len > 0 && dst[sb.len - 1] != '/') sb.putc('/');
    sb.puts(name);
}

static void init_paths(const char *work_dir, const char *mods_dir) {
    join_path(g_paths.s1,        sizeof(g_paths.s1),        work_dir, "dexp_s1.jpg");
    join_path(g_paths.s2,        sizeof(g_paths.s2),        work_dir, "dexp_s2.jpg");
    join_path(g_paths.ghost_req, sizeof(g_paths.ghost_req), work_dir, "dexp.ghost");
    join_path(g_paths.ghost_tmp, sizeof(g_paths.ghost_tmp), work_dir, "dexp_ghost.raw.tmp");
    join_path(g_paths.ghost_raw, sizeof(g_paths.ghost_raw), work_dir, "dexp_ghost.raw");
    join_path(g_paths.job,       sizeof(g_paths.job),       work_dir, "dexp.job");
    join_path(g_paths.res_tmp,  sizeof(g_paths.res_tmp),  work_dir, "dexp.res.tmp");
    join_path(g_paths.res,      sizeof(g_paths.res),      work_dir, "dexp.res");
    join_path(g_paths.out_tmp,  sizeof(g_paths.out_tmp),  work_dir, "dexp_out.jpg.tmp");
    join_path(g_paths.out_main, sizeof(g_paths.out_main), work_dir, "dexp_out.jpg");
    join_path(g_paths.scr_tmp,  sizeof(g_paths.scr_tmp),  work_dir, "dexp_scr.jpg.tmp");
    join_path(g_paths.out_scr,  sizeof(g_paths.out_scr),  work_dir, "dexp_scr.jpg");
    join_path(g_paths.thum_tmp, sizeof(g_paths.thum_tmp), work_dir, "dexp_thum.jpg.tmp");
    join_path(g_paths.out_thum, sizeof(g_paths.out_thum), work_dir, "dexp_thum.jpg");
    join_path(g_paths.ready,    sizeof(g_paths.ready),    mods_dir, "dexp.ready");
    join_path(g_paths.log,      sizeof(g_paths.log),      mods_dir, "dexp.log");
    join_path(g_paths.pid,      sizeof(g_paths.pid),      mods_dir, "dexp_worker.pid");
}

static uint32_t now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

static void log_line(const char *msg) {
    struct stat st;
    int flags = O_WRONLY | O_CREAT | O_APPEND;
    if (stat(g_paths.log, &st) == 0 && st.st_size > 16384) {
        flags = O_WRONLY | O_CREAT | O_TRUNC;
    }
    int fd = open(g_paths.log, flags, 0644);
    if (fd < 0) return;
    char buf[384];
    sbuf sb(buf, sizeof(buf));
    sb.putc('['); sb.putu(now_ms()); sb.puts("] "); sb.puts(msg); sb.putc('\n');
    ssize_t w = write(fd, sb.p, sb.len);
    (void)w;
    close(fd);
}

static int read_exact(int fd, unsigned char *buf, size_t len) {
    while (len > 0) {
        ssize_t n = read(fd, buf, len);
        if (n <= 0) return 0;
        buf += (size_t)n;
        len -= (size_t)n;
    }
    return 1;
}

static int write_exact(int fd, const unsigned char *buf, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, buf, len);
        if (n <= 0) return 0;
        buf += (size_t)n;
        len -= (size_t)n;
    }
    return 1;
}

static int write_file_atomic(const char *tmp_path, const char *final_path,
                             const unsigned char *data, size_t len) {
    int fd = open(tmp_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return 0;
    int ok = write_exact(fd, data, len);
    if (close(fd) != 0) ok = 0;
    if (!ok) { unlink(tmp_path); return 0; }
    if (rename(tmp_path, final_path) != 0) { unlink(tmp_path); return 0; }
    return 1;
}

static uint32_t get_le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void put_le32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

/* ---------------- Fast picojpeg decoder (single-threaded only!) ---------------- */

struct pjpg_reader {
    int fd, failed;
    unsigned left, pos, end;
    unsigned char buf[16384];
};

static unsigned char pjpg_cb(unsigned char *dst, unsigned char cap,
                             unsigned char *cnt, void *ctx) {
    pjpg_reader *r = (pjpg_reader *)ctx;
    if (r->pos == r->end) {
        unsigned chunk = r->left < sizeof(r->buf) ? r->left : (unsigned)sizeof(r->buf);
        ssize_t n = chunk ? read(r->fd, r->buf, chunk) : 0;
        if (n < 0 || (unsigned)n > chunk) { r->failed = 1; *cnt = 0; return PJPG_STREAM_READ_ERROR; }
        r->left -= (unsigned)n;
        r->pos = 0;
        r->end = (unsigned)n;
    }
    unsigned avail = r->end - r->pos;
    unsigned n = avail < cap ? avail : cap;
    if (n) { memcpy(dst, r->buf + r->pos, n); r->pos += n; }
    *cnt = (unsigned char)n;
    return 0;
}

struct rgb_image {
    unsigned char *px;
    int w, h;
    rgb_image() : px(NULL), w(0), h(0) {}
    void free_px() { if (px) { free(px); px = NULL; } w = h = 0; }
    ~rgb_image() { free_px(); }
};

static int decode_jpeg_file(const char *path, rgb_image *img) {
    img->free_px();
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    off_t fsz = lseek(fd, 0, SEEK_END);
    if (fsz < 64 || (uint64_t)fsz > MAX_INPUT_BYTES) { close(fd); return -2; }
    if (lseek(fd, 0, SEEK_SET) != 0) { close(fd); return -3; }

    pjpg_reader rd;
    rd.fd = fd; rd.failed = 0; rd.left = (unsigned)fsz; rd.pos = 0; rd.end = 0;
    pjpeg_image_info_t info;
    memset(&info, 0, sizeof(info));
    if (pjpeg_decode_init(&info, pjpg_cb, &rd, 0) != 0 || rd.failed) { close(fd); return -4; }

    unsigned char reduce = 0;
    if (info.m_width > 2400 || info.m_height > 2400) {
        reduce = 1;
        if (lseek(fd, 0, SEEK_SET) != 0) { close(fd); return -3; }
        rd.failed = 0; rd.left = (unsigned)fsz; rd.pos = 0; rd.end = 0;
        memset(&info, 0, sizeof(info));
        if (pjpeg_decode_init(&info, pjpg_cb, &rd, 1) != 0 || rd.failed) { close(fd); return -4; }
    }

    int w = reduce ? (info.m_width + 7) / 8 : info.m_width;
    int h = reduce ? (info.m_height + 7) / 8 : info.m_height;
    if (w < 16 || h < 16 || (uint64_t)w * (uint64_t)h * 3u > MAX_RGB_BYTES) { close(fd); return -5; }
    img->px = (unsigned char *)malloc((size_t)w * (size_t)h * 3u);
    if (!img->px) { close(fd); return -6; }
    img->w = w; img->h = h;

    int row_step = reduce ? (info.m_MCUHeight / 8) : info.m_MCUHeight;
    int col_step = reduce ? (info.m_MCUWidth / 8) : info.m_MCUWidth;
    for (int my = 0; my < info.m_MCUSPerCol; ++my) {
        for (int mx = 0; mx < info.m_MCUSPerRow; ++mx) {
            if (pjpeg_decode_mcu() != 0 || rd.failed) { close(fd); img->free_px(); return -7; }
            if (reduce) {
                for (int by = 0; by < row_step; ++by) {
                    int iy = my * row_step + by;
                    if (iy >= h) continue;
                    for (int bx = 0; bx < col_step; ++bx) {
                        int ix = mx * col_step + bx;
                        if (ix >= w) continue;
                        unsigned src = (col_step == 1 && row_step == 2) ? (unsigned)(by * 2) : (unsigned)(by * 2 + bx);
                        unsigned char *dst = img->px + ((size_t)iy * (size_t)w + (size_t)ix) * 3u;
                        unsigned char r = info.m_pMCUBufR[src];
                        dst[0] = r;
                        dst[1] = (info.m_comps == 1) ? r : info.m_pMCUBufG[src];
                        dst[2] = (info.m_comps == 1) ? r : info.m_pMCUBufB[src];
                    }
                }
            } else {
                for (int by = 0; by < info.m_MCUHeight; by += 8) {
                    for (int bx = 0; bx < info.m_MCUWidth; bx += 8) {
                        int base_x = mx * info.m_MCUWidth + bx;
                        if (base_x >= w) continue;
                        unsigned blk_off = (unsigned)(bx * 8 + by * 16);
                        int cols = (w - base_x < 8) ? (w - base_x) : 8;
                        for (int y = 0; y < 8; ++y) {
                            int iy = my * info.m_MCUHeight + by + y;
                            if (iy >= h) continue;
                            unsigned char *dst = img->px + ((size_t)iy * (size_t)w + (size_t)base_x) * 3u;
                            const unsigned char *pr = info.m_pMCUBufR + blk_off + (unsigned)(y * 8);
                            if (info.m_comps == 1) {
                                for (int x = 0; x < cols; ++x) {
                                    unsigned char r = pr[x];
                                    dst[x * 3 + 0] = r; dst[x * 3 + 1] = r; dst[x * 3 + 2] = r;
                                }
                            } else {
                                const unsigned char *pg = info.m_pMCUBufG + blk_off + (unsigned)(y * 8);
                                const unsigned char *pb = info.m_pMCUBufB + blk_off + (unsigned)(y * 8);
                                for (int x = 0; x < cols; ++x) {
                                    dst[x * 3 + 0] = pr[x];
                                    dst[x * 3 + 1] = pg[x];
                                    dst[x * 3 + 2] = pb[x];
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    close(fd);
    return 0;
}

/* ---------------- Canon 5-mode Pixel Blending ---------------- */

static inline unsigned char blend_ch(unsigned a, unsigned b, int mode) {
    if (mode == BLEND_LIGHTEN) return (unsigned char)(a > b ? a : b);
    if (mode == BLEND_AVERAGE) return (unsigned char)((a + b + 1u) >> 1);
    if (mode == BLEND_ADD) { unsigned s = a + b; return (unsigned char)(s > 255u ? 255u : s); }
    if (mode == BLEND_DARKEN) return (unsigned char)(a < b ? a : b);
    /* BLEND_SCREEN: 255 - round((255-a)*(255-b)/255) without division */
    unsigned t = (255u - a) * (255u - b) + 128u;
    return (unsigned char)(255u - ((t + (t >> 8)) >> 8));
}

static void blend_images(rgb_image *dst, const rgb_image *src, int mode) {
    if (dst->w == src->w && dst->h == src->h) {
        size_t total = (size_t)dst->w * (size_t)dst->h * 3u;
        unsigned char *d = dst->px;
        const unsigned char *s = src->px;
        switch (mode) {
        case BLEND_LIGHTEN:
            for (size_t i = 0; i < total; ++i) if (s[i] > d[i]) d[i] = s[i];
            return;
        case BLEND_AVERAGE:
            for (size_t i = 0; i < total; ++i) d[i] = (unsigned char)(((unsigned)d[i] + (unsigned)s[i] + 1u) >> 1);
            return;
        case BLEND_ADD:
            for (size_t i = 0; i < total; ++i) {
                unsigned sum = (unsigned)d[i] + (unsigned)s[i];
                d[i] = (unsigned char)(sum > 255u ? 255u : sum);
            }
            return;
        case BLEND_DARKEN:
            for (size_t i = 0; i < total; ++i) if (s[i] < d[i]) d[i] = s[i];
            return;
        default: /* BLEND_SCREEN */
            for (size_t i = 0; i < total; ++i) {
                unsigned t = (255u - (unsigned)d[i]) * (255u - (unsigned)s[i]) + 128u;
                d[i] = (unsigned char)(255u - ((t + (t >> 8)) >> 8));
            }
            return;
        }
    }
    for (int y = 0; y < dst->h; ++y) {
        int sy = (int)(((uint64_t)y * (uint64_t)src->h) / (uint64_t)dst->h);
        if (sy >= src->h) sy = src->h - 1;
        unsigned char *drow = dst->px + (size_t)y * (size_t)dst->w * 3u;
        const unsigned char *srow = src->px + (size_t)sy * (size_t)src->w * 3u;
        for (int x = 0; x < dst->w; ++x) {
            int sx = (int)(((uint64_t)x * (uint64_t)src->w) / (uint64_t)dst->w);
            if (sx >= src->w) sx = src->w - 1;
            drow[x * 3 + 0] = blend_ch(drow[x * 3 + 0], srow[sx * 3 + 0], mode);
            drow[x * 3 + 1] = blend_ch(drow[x * 3 + 1], srow[sx * 3 + 1], mode);
            drow[x * 3 + 2] = blend_ch(drow[x * 3 + 2], srow[sx * 3 + 2], mode);
        }
    }
}

/* ---------------- Sony-Compatible Baseline DCT (SOF0) + YUV 4:2:2 (H2V1) Encoder ---------------- */

struct mem_out_stream : jpge::output_stream {
    unsigned char *buf;
    size_t cap, len;
    int overflow;
    mem_out_stream(unsigned char *b, size_t c) : buf(b), cap(c), len(0), overflow(0) {}
    bool put_buf(const void *data, int n) override {
        if (n < 0 || (size_t)n > cap - len) { overflow = 1; return false; }
        if (n > 0) { memcpy(buf + len, data, (size_t)n); len += (size_t)n; }
        return true;
    }
};

/* Strip jpge's 18-byte JFIF APP0 segment after SOI so output is pure DCF/EXIF (FF D8 FF DB ...),
 * matching Sony hardware JPEG encoder output verbatim for StillWriterFilter & Playback. */
static size_t strip_jfif_app0(unsigned char *buf, size_t len) {
    if (len >= 22 && buf[0] == 0xff && buf[1] == 0xd8 &&
        buf[2] == 0xff && buf[3] == 0xe0 && buf[4] == 0x00 && buf[5] == 0x10 &&
        memcmp(buf + 6, "JFIF\0", 5) == 0) {
        memmove(buf + 2, buf + 20, len - 20);
        return len - 18;
    }
    return len;
}

static int encode_rgb_422_mem(const unsigned char *rgb, int w, int h, int quality,
                              unsigned char *out_buf, size_t out_cap, size_t *out_len) {
    mem_out_stream ms(out_buf, out_cap);
    jpge::params p;
    p.m_quality = quality;
    p.m_subsampling = jpge::H2V1; /* YUV 4:2:2 (2x1x1) required by Sony hardware playback! */
    p.m_use_std_tables = true;    /* ISO Annex K standard tables for maximum Sony hardware decoder compat */
    jpge::jpeg_encoder enc;
    if (!enc.init(&ms, w, h, 3, p)) return 0;
    for (int y = 0; y < h; ++y) {
        if (!enc.process_scanline(rgb + (size_t)y * (size_t)w * 3u)) return 0;
    }
    if (!enc.process_scanline(NULL)) return 0;
    enc.deinit();
    if (ms.overflow || ms.len < 64) return 0;
    *out_len = strip_jfif_app0(out_buf, ms.len);
    return 1;
}

/* Probe whether Sony's screenNail buffer in DRAM already carries the 162-byte Sony APP1 header:
 *   FF D8 | FF E1 00 A0 "Exif\0\0" ... [offset 128..131 = uint32 LE raw_jpeg_len_with_SOI] ...
 * If present, save all 162 bytes so we preserve it verbatim (with updated payload length). */
static size_t probe_sony_scr_app1(const char *path, unsigned char app1_out[162]) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    unsigned char hdr[164];
    int ok = read_exact(fd, hdr, sizeof(hdr));
    close(fd);
    if (!ok) return 0;
    if (hdr[0] == 0xff && hdr[1] == 0xd8 &&
        hdr[2] == 0xff && hdr[3] == 0xe1 &&
        hdr[4] == 0x00 && hdr[5] == 0xa0 &&
        memcmp(hdr + 6, "Exif\0\0", 6) == 0) {
        memcpy(app1_out, hdr + 2, 162);
        return 162;
    }
    return 0;
}

static int write_scr_with_optional_app1(const char *scr_tmp, const char *scr_path,
                                        const unsigned char *app1, size_t app1_len,
                                        const unsigned char *raw_jpg, size_t raw_len,
                                        uint32_t *out_scr_sz) {
    if (app1_len == 0) {
        int ok = scr_tmp ? write_file_atomic(scr_tmp, scr_path, raw_jpg, raw_len) : 0;
        if (!ok) return 0;
        *out_scr_sz = (uint32_t)raw_len;
        return 1;
    }
    /* Patch Sony's private length field at app1[128..131] = raw_jpg_len (verified on real A6400 JPEGs) */
    unsigned char patched[162];
    memcpy(patched, app1, 162);
    put_le32(patched + 128, (uint32_t)raw_len);
    size_t total = 2 + 162 + (raw_len - 2);
    unsigned char *comb = (unsigned char *)malloc(total);
    if (!comb) return 0;
    comb[0] = 0xff; comb[1] = 0xd8;
    memcpy(comb + 2, patched, 162);
    memcpy(comb + 164, raw_jpg + 2, raw_len - 2);
    int ok = scr_tmp ? write_file_atomic(scr_tmp, scr_path, comb, total) : 0;
    free(comb);
    if (!ok) return 0;
    *out_scr_sz = (uint32_t)total;
    return 1;
}

static void build_thumb_160x120_rgb(const unsigned char *rgb, int w, int h, unsigned char *thumb) {
    const int tw = 160, th = 120;
    memset(thumb, 0, (size_t)(tw * th * 3));
    /* Letterbox 3:2 -> 4:3 (160x106 centered in 160x120 black bars, matching Sony stock IFD1) */
    int draw_w = tw, draw_h = th, ox = 0, oy = 0;
    if (w * th > h * tw) {
        draw_h = (h * tw) / w;
        if (draw_h < 1) draw_h = 1;
        if (draw_h > th) draw_h = th;
        oy = (th - draw_h) / 2;
    } else {
        draw_w = (w * th) / h;
        if (draw_w < 1) draw_w = 1;
        if (draw_w > tw) draw_w = tw;
        ox = (tw - draw_w) / 2;
    }
    for (int y = 0; y < draw_h; ++y) {
        int sy = (int)(((uint64_t)y * (uint64_t)h) / (uint64_t)draw_h);
        if (sy >= h) sy = h - 1;
        const unsigned char *srow = rgb + (size_t)sy * (size_t)w * 3u;
        unsigned char *drow = thumb + (size_t)(oy + y) * (size_t)tw * 3u + (size_t)ox * 3u;
        for (int x = 0; x < draw_w; ++x) {
            int sx = (int)(((uint64_t)x * (uint64_t)w) / (uint64_t)draw_w);
            if (sx >= w) sx = w - 1;
            drow[x * 3 + 0] = srow[sx * 3 + 0];
            drow[x * 3 + 1] = srow[sx * 3 + 1];
            drow[x * 3 + 2] = srow[sx * 3 + 2];
        }
    }
}

/* ---------------- Core Blend + Budget-Aware Encode ---------------- */

static int blend_and_encode_files(const char *in1, const char *in2, int mode,
                                  uint32_t main_cap, uint32_t scr_cap, uint32_t thum_cap,
                                  const char *out_tmp, const char *out_path,
                                  const char *scr_tmp, const char *scr_path,
                                  const char *thum_tmp, const char *thum_path,
                                  int unlink_s2_early,
                                  uint32_t *out_main_sz, uint32_t *out_scr_sz, uint32_t *out_thum_sz,
                                  int *used_q_out, int *scr_q_out, int *w_out, int *h_out) {
    *out_main_sz = 0u;
    *out_scr_sz = 0u;
    *out_thum_sz = 0u;
    if (used_q_out) *used_q_out = 0;
    if (scr_q_out) *scr_q_out = 0;
    if (w_out) *w_out = 0;
    if (h_out) *h_out = 0;

    unsigned char scr_app1[162];
    size_t scr_app1_len = scr_path ? probe_sony_scr_app1(in2, scr_app1) : 0;

    rgb_image img1, img2;
    if (decode_jpeg_file(in1, &img1) != 0) return -1;
    if (decode_jpeg_file(in2, &img2) != 0) return -2;
    if (unlink_s2_early) unlink(in2);

    blend_images(&img1, &img2, mode);
    img2.free_px(); /* Halve peak RAM before JPEG encoding */

    if (w_out) *w_out = img1.w;
    if (h_out) *h_out = img1.h;

    /* 1. Encode mainJpg (1616x1080, crisp Q=92 by default, YUV 4:2:2 Baseline DCT + Annex K) */
    size_t enc_cap = MAX_OUT_BUF;
    if (main_cap >= 4096u && (size_t)main_cap < enc_cap) enc_cap = (size_t)main_cap;
    unsigned char *out_buf = (unsigned char *)malloc(enc_cap);
    if (!out_buf) return -3;

    size_t got_len = 0;
    int chosen_q = 0;
    const int main_qs[4] = {92, 84, 72, 56};
    for (int i = 0; i < 4; ++i) {
        size_t l = 0;
        if (encode_rgb_422_mem(img1.px, img1.w, img1.h, main_qs[i], out_buf, enc_cap, &l) &&
            (main_cap == 0u || l <= (size_t)main_cap)) {
            got_len = l;
            chosen_q = main_qs[i];
            break;
        }
    }
    if (chosen_q == 0 || got_len < 64) { free(out_buf); return -4; }

    int wr_ok = out_tmp ? write_file_atomic(out_tmp, out_path, out_buf, got_len) : 0;
    if (!out_tmp) {
        int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) { wr_ok = write_exact(fd, out_buf, got_len); if (close(fd) != 0) wr_ok = 0; }
    }
    if (!wr_ok) { free(out_buf); return -5; }

    *out_main_sz = (uint32_t)got_len;
    if (used_q_out) *used_q_out = chosen_q;

    /* 2. Build screenNail STRICTLY <= scr_cap IN-PLACE (so Sony's scr_ptr NEVER moves!).
     *    - Fast 1-pass path: if mainJpg (+ optional 162B APP1) already fits scr_cap, reuse it!
     *    - Otherwise re-encode screenNail stepping down Q=84..24 until <= scr_cap. */
    if (scr_path && scr_cap >= 4096u) {
        int sq = 0;
        if (got_len + scr_app1_len <= (size_t)scr_cap) {
            sq = chosen_q;
            if (scr_app1_len > 0) {
                write_scr_with_optional_app1(scr_tmp, scr_path, scr_app1, scr_app1_len,
                                             out_buf, got_len, out_scr_sz);
            } else {
                /* Byte-identical to dexp_out.jpg: out_scr_sz=0 tells double_exp.c to reuse dexp_out.jpg */
                *out_scr_sz = 0u;
            }
        } else {
            size_t scr_raw_cap = (size_t)scr_cap > scr_app1_len ? (size_t)scr_cap - scr_app1_len : 0;
            const int scr_qs[7] = {84, 76, 68, 58, 46, 34, 24};
            for (int i = 0; i < 7 && scr_raw_cap >= 1024; ++i) {
                size_t sl = 0;
                if (encode_rgb_422_mem(img1.px, img1.w, img1.h, scr_qs[i], out_buf, scr_raw_cap, &sl) &&
                    sl + scr_app1_len <= (size_t)scr_cap) {
                    if (write_scr_with_optional_app1(scr_tmp, scr_path, scr_app1, scr_app1_len,
                                                     out_buf, sl, out_scr_sz)) {
                        sq = scr_qs[i];
                    }
                    break;
                }
            }
        }
        if (scr_q_out) *scr_q_out = sq;
    }
    free(out_buf);

    /* 3. Encode 160x120 4:3 letterboxed IFD1 thumbnail (YUV 4:2:2 Baseline DCT + Annex K) */
    if (thum_path && (thum_cap == 0u || thum_cap >= 512u)) {
        unsigned char thumb_rgb[160 * 120 * 3];
        build_thumb_160x120_rgb(img1.px, img1.w, img1.h, thumb_rgb);
        unsigned char tbuf[MAX_THUM_BUF];
        size_t tcap = (thum_cap >= 512u && thum_cap < sizeof(tbuf)) ? (size_t)thum_cap : sizeof(tbuf);
        const int tqs[5] = {75, 60, 45, 30, 18};
        size_t tlen = 0;
        for (int i = 0; i < 5; ++i) {
            if (encode_rgb_422_mem(thumb_rgb, 160, 120, tqs[i], tbuf, tcap, &tlen) && tlen <= tcap) {
                break;
            }
            tlen = 0;
        }
        if (tlen >= 64) {
            int tw_ok = thum_tmp ? write_file_atomic(thum_tmp, thum_path, tbuf, tlen) : 0;
            if (!thum_tmp) {
                int fd = open(thum_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd >= 0) { tw_ok = write_exact(fd, tbuf, tlen); if (close(fd) != 0) tw_ok = 0; }
            }
            if (tw_ok) *out_thum_sz = (uint32_t)tlen;
        }
    }
    return 0;
}

/* ---------------- Live View Ghost Overlay Builder (540x480 RGBA4444, Bayer 2x2 dithered) ---------------- */

#define GHOST_W 540
#define GHOST_H 480
#define GHOST_BYTES (GHOST_W * GHOST_H * 2u)

static int build_ghost_rgba4444(const char *src_jpg, uint32_t alpha_nibble,
                                const char *tmp_path, const char *out_path) {
    if (alpha_nibble < 1u || alpha_nibble > 14u) alpha_nibble = 6u;
    rgb_image img;
    if (decode_jpeg_file(src_jpg, &img) != 0) return -1;

    uint16_t *out = (uint16_t *)malloc(GHOST_BYTES);
    if (!out) return -2;

    /* 2x2 ordered Bayer matrix (0..12 step 4) eliminates 4-bit RGBA4444 color banding */
    static const int bayer2x2[2][2] = { { 0, 8 }, { 12, 4 } };
    const int w = img.w, h = img.h;
    const unsigned char *rgb = img.px;

    for (int y = 0; y < GHOST_H; ++y) {
        int sy0 = (int)(((uint64_t)y * (uint64_t)h) / (uint64_t)GHOST_H);
        int sy1 = sy0 + 1;
        if (sy0 >= h) sy0 = h - 1;
        if (sy1 >= h) sy1 = h - 1;
        const unsigned char *r0 = rgb + (size_t)sy0 * (size_t)w * 3u;
        const unsigned char *r1 = rgb + (size_t)sy1 * (size_t)w * 3u;
        uint16_t *drow = out + (size_t)y * (size_t)GHOST_W;
        const int *brow = bayer2x2[y & 1];

        for (int x = 0; x < GHOST_W; ++x) {
            int sx0 = (int)(((uint64_t)x * (uint64_t)w) / (uint64_t)GHOST_W);
            int sx1 = sx0 + 1;
            if (sx0 >= w) sx0 = w - 1;
            if (sx1 >= w) sx1 = w - 1;
            size_t o0 = (size_t)sx0 * 3u;
            size_t o1 = (size_t)sx1 * 3u;
            /* 2x2 box filter keeps downscaled ghost clean & anti-aliased */
            int r = ((int)r0[o0 + 0] + r0[o1 + 0] + r1[o0 + 0] + r1[o1 + 0] + 2) >> 2;
            int g = ((int)r0[o0 + 1] + r0[o1 + 1] + r1[o0 + 1] + r1[o1 + 1] + 2) >> 2;
            int b = ((int)r0[o0 + 2] + r0[o1 + 2] + r1[o0 + 2] + r1[o1 + 2] + 2) >> 2;
            int d = brow[x & 1];
            int r4 = (r + d) >> 4; if (r4 > 15) r4 = 15;
            int g4 = (g + d) >> 4; if (g4 > 15) g4 = 15;
            int b4 = (b + d) >> 4; if (b4 > 15) b4 = 15;
            drow[x] = (uint16_t)((r4 << 12) | (g4 << 8) | (b4 << 4) | (int)alpha_nibble);
        }
    }
    img.free_px();

    int ok = tmp_path ? write_file_atomic(tmp_path, out_path, (const unsigned char *)out, GHOST_BYTES) : 0;
    if (!tmp_path) {
        int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) { ok = write_exact(fd, (const unsigned char *)out, GHOST_BYTES); if (close(fd) != 0) ok = 0; }
    }
    free(out);
    return ok ? 0 : -3;
}

static int try_process_ghost(void) {
    int fd = open(g_paths.ghost_req, O_RDONLY);
    if (fd < 0) return 0;
    unsigned char gb[12];
    int ok = read_exact(fd, gb, sizeof(gb));
    close(fd);
    unlink(g_paths.ghost_req);
    if (!ok || gb[0] != 'D' || gb[1] != 'G' || gb[2] != 'H' || gb[3] != 'O') return 1;
    uint32_t seq   = get_le32(gb + 4);
    uint32_t alpha = get_le32(gb + 8);
    uint32_t t0 = now_ms();
    int rc = build_ghost_rgba4444(g_paths.s1, alpha, g_paths.ghost_tmp, g_paths.ghost_raw);
    uint32_t dt = now_ms() - t0;
    char msg[128];
    sbuf sb(msg, sizeof(msg));
    if (rc == 0) {
        sb.puts("GHOST_OK seq="); sb.putu(seq); sb.puts(" a="); sb.putu(alpha); sb.puts(" ms="); sb.putu(dt);
    } else {
        sb.puts("GHOST_ERR seq="); sb.putu(seq); sb.puts(" rc="); sb.puti(rc);
    }
    log_line(sb.p);
    return 1;
}

/* ---------------- IPC Job Handler & Daemon Loop ---------------- */

static void write_ipc_res(uint32_t seq, uint32_t status,
                          uint32_t out_main_sz, uint32_t out_scr_sz, uint32_t out_thum_sz) {
    unsigned char rb[24];
    rb[0] = 'D'; rb[1] = 'R'; rb[2] = 'E'; rb[3] = 'S';
    put_le32(rb + 4, seq);
    put_le32(rb + 8, status);
    put_le32(rb + 12, out_main_sz);
    put_le32(rb + 16, out_scr_sz);
    put_le32(rb + 20, out_thum_sz);
    write_file_atomic(g_paths.res_tmp, g_paths.res, rb, sizeof(rb));
}

static int try_process_job(void) {
    int fd = open(g_paths.job, O_RDONLY);
    if (fd < 0) return 0;
    unsigned char jb[24];
    int ok = read_exact(fd, jb, sizeof(jb));
    close(fd);
    unlink(g_paths.job);
    unlink(g_paths.ghost_req);
    unlink(g_paths.ghost_raw);
    if (!ok || jb[0] != 'D' || jb[1] != 'J' || jb[2] != 'O' || jb[3] != 'B') {
        log_line("JOB_BAD_HDR");
        return 1;
    }

    uint32_t seq      = get_le32(jb + 4);
    uint32_t mode     = get_le32(jb + 8);
    uint32_t main_cap = get_le32(jb + 12);
    uint32_t scr_cap  = get_le32(jb + 16);
    uint32_t thum_cap = get_le32(jb + 20);
    if (mode > 4u) mode = BLEND_SCREEN;

    uint32_t t0 = now_ms();
    uint32_t out_main_sz = 0u, out_scr_sz = 0u, out_thum_sz = 0u;
    int used_q = 0, scr_q = 0, w = 0, h = 0;
    int rc = blend_and_encode_files(g_paths.s1, g_paths.s2, (int)mode,
                                    main_cap, scr_cap, thum_cap,
                                    g_paths.out_tmp, g_paths.out_main,
                                    g_paths.scr_tmp, g_paths.out_scr,
                                    g_paths.thum_tmp, g_paths.out_thum,
                                    1, &out_main_sz, &out_scr_sz, &out_thum_sz,
                                    &used_q, &scr_q, &w, &h);
    uint32_t dt = now_ms() - t0;

    if (rc == 0) {
        write_ipc_res(seq, 0u, out_main_sz, out_scr_sz, out_thum_sz);
        char msg[256];
        sbuf sb(msg, sizeof(msg));
        sb.puts("BLEND_OK seq="); sb.putu(seq);
        sb.puts(" mode="); sb.putu(mode);
        sb.putc(' '); sb.puti(w); sb.putc('x'); sb.puti(h);
        sb.puts(" main="); sb.putu(out_main_sz);
        sb.puts(" q="); sb.puti(used_q);
        sb.puts(" scr="); sb.putu(out_scr_sz ? out_scr_sz : out_main_sz);
        sb.puts(" sq="); sb.puti(scr_q);
        sb.puts(" thum="); sb.putu(out_thum_sz);
        sb.puts(" ms="); sb.putu(dt);
        log_line(sb.p);
    } else {
        write_ipc_res(seq, (uint32_t)(-rc), 0u, 0u, 0u);
        char msg[128];
        sbuf sb(msg, sizeof(msg));
        sb.puts("BLEND_ERR seq="); sb.putu(seq);
        sb.puts(" rc="); sb.puti(rc);
        sb.puts(" ms="); sb.putu(dt);
        log_line(sb.p);
    }
    return 1;
}

static void write_ready_marker(void) {
    int fd = open(g_paths.ready, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        write_fd_str(fd, "OK\n");
        close(fd);
    }
}

static void manage_pid_file(void) {
    int pfd = open(g_paths.pid, O_RDONLY);
    if (pfd >= 0) {
        char pb[32];
        ssize_t n = read(pfd, pb, sizeof(pb) - 1);
        close(pfd);
        if (n > 0) {
            pb[n] = '\0';
            pid_t old_pid = (pid_t)atoi(pb);
            if (old_pid > 1 && old_pid != getpid()) {
                kill(old_pid, SIGTERM);
                usleep(50000);
            }
        }
    }
    pfd = open(g_paths.pid, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (pfd >= 0) {
        char pb[32];
        sbuf sb(pb, sizeof(pb));
        sb.puti((int32_t)getpid()); sb.putc('\n');
        ssize_t w = write(pfd, sb.p, sb.len);
        (void)w;
        close(pfd);
    }
}

static int parse_mode_name(const char *s) {
    if (strcmp(s, "screen") == 0) return BLEND_SCREEN;
    if (strcmp(s, "lighten") == 0) return BLEND_LIGHTEN;
    if (strcmp(s, "average") == 0) return BLEND_AVERAGE;
    if (strcmp(s, "add") == 0) return BLEND_ADD;
    if (strcmp(s, "darken") == 0) return BLEND_DARKEN;
    return -1;
}

int main(int argc, char **argv) {
    const char *work_dir = "/tmp_bt";
    const char *mods_dir = "/tmp_bt/mods";
    int argi = 1;
    if (argi + 1 < argc && strcmp(argv[argi], "--dir") == 0) {
        work_dir = argv[argi + 1];
        mods_dir = argv[argi + 1];
        argi += 2;
    }
    init_paths(work_dir, mods_dir);

    if (argi < argc && strcmp(argv[argi], "--daemon") == 0) {
        signal(SIGTERM, on_sig);
        signal(SIGINT, on_sig);
        signal(SIGPIPE, SIG_IGN);
        setpriority(PRIO_PROCESS, 0, 10);
        manage_pid_file();
        unlink(g_paths.job);
        unlink(g_paths.res);
        unlink(g_paths.ghost_req);
        unlink(g_paths.ghost_raw);
        write_ready_marker();
        log_line("DAEMON_READY_V2_NATIVE");
        while (!g_stop) {
            if (!try_process_job() && !try_process_ghost()) {
                usleep(10000); /* 10ms poll — wakes immediately when Shot #1/#2 arrives */
            }
        }
        unlink(g_paths.ready);
        unlink(g_paths.ghost_raw);
        log_line("DAEMON_STOP");
        return 0;
    }

    if (argi < argc && strcmp(argv[argi], "--ipc-once") == 0) {
        write_ready_marker();
        for (int i = 0; i < 200; ++i) {
            if (try_process_job()) {
                unlink(g_paths.ready);
                return 0;
            }
            usleep(10000);
        }
        unlink(g_paths.ready);
        return 2;
    }

    if (argi + 3 <= argc && strcmp(argv[argi], "--ghost") == 0) {
        uint32_t t0 = now_ms();
        int rc = build_ghost_rgba4444(argv[argi + 1], 6u, NULL, argv[argi + 2]);
        uint32_t dt = now_ms() - t0;
        if (rc != 0) {
            write_fd_str(2, "ghost failed\n");
            return 1;
        }
        char out[96];
        sbuf sb(out, sizeof(out));
        sb.puts("GHOST_OK 540x480 bytes=518400 ms="); sb.putu(dt); sb.putc('\n');
        write_fd_str(1, out);
        return 0;
    }

    if (argi + 4 <= argc && strcmp(argv[argi], "--blend") == 0) {
        int mode = parse_mode_name(argv[argi + 1]);
        if (mode < 0) {
            write_fd_str(2, "error: invalid blend mode\n");
            return 2;
        }
        const char *thum_out = (argi + 5 < argc) ? argv[argi + 5] : NULL;
        uint32_t out_main_sz = 0u, out_scr_sz = 0u, out_thum_sz = 0u;
        int used_q = 0, scr_q = 0, w = 0, h = 0;
        uint32_t t0 = now_ms();
        int rc = blend_and_encode_files(argv[argi + 2], argv[argi + 3], mode,
                                        0u, 0u, 0u,
                                        NULL, argv[argi + 4],
                                        NULL, NULL,
                                        NULL, thum_out,
                                        0, &out_main_sz, &out_scr_sz, &out_thum_sz,
                                        &used_q, &scr_q, &w, &h);
        uint32_t dt = now_ms() - t0;
        if (rc != 0) {
            char err[96];
            sbuf sb(err, sizeof(err));
            sb.puts("blend failed rc="); sb.puti(rc); sb.putc('\n');
            write_fd_str(2, sb.p);
            return 1;
        }
        char out[160];
        sbuf sb(out, sizeof(out));
        sb.puts("BLEND_OK mode="); sb.puts(argv[argi + 1]);
        sb.putc(' '); sb.puti(w); sb.putc('x'); sb.puti(h);
        sb.puts(" main="); sb.putu(out_main_sz);
        sb.puts(" q="); sb.puti(used_q);
        sb.puts(" thum="); sb.putu(out_thum_sz);
        sb.puts(" ms="); sb.putu(dt); sb.putc('\n');
        write_fd_str(1, sb.p);
        return 0;
    }

    write_fd_str(2, "usage: dexp_worker [--dir DIR] --daemon | --ipc-once | --blend screen|lighten|average|add|darken IN1 IN2 OUT [THUM_OUT]\n");
    return 2;
}

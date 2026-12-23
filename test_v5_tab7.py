"""Host-only unit tests for V5.3.0 Tab 7 open-source tooling and tables."""
from pathlib import Path
import importlib.util
import shutil
import struct
import subprocess
import tempfile
import unittest

REPO_ROOT = Path(__file__).resolve().parent
V5_ROOT = REPO_ROOT / "v5-tab7"


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, str(path))
    mod = importlib.util.module_from_spec(spec)
    assert spec and spec.loader
    spec.loader.exec_module(mod)
    return mod


class V5Tab7Tests(unittest.TestCase):
    def test_v5_tree_layout_and_required_files(self):
        required = [
            "mlv2/core_qemu.c",
            "mlv2/mlv2.h",
            "mlv2/mlv2_sys.h",
            "mlv2/mlv2_guard.c",
            "mlv2/package.py",
            "mods/film_sim_tab7.c",
            "mods/film_sim_color_math.h",
            "mods/sd_raw_reader.h",
            "mods/film_sim_tab7_data.h",
            "mods/sd_lut_pack.c",
            "mods/shutter_sound.c",
            "mods/perf_fix.c",
            "mods/display_cal.c",
            "mods/cine422.c",
            "mods/safe_reset.c",
            "mods/rear_lcd_60fps.c",
            "mods/wifi_5ghz.c",
            "mods/mods_tab_look_qemu.c",
            "tools/build_tab7.sh",
            "tools/pack_mod_v2.py",
            "tools/gen_data.py",
            "tools/make_tab_icon_zh.py",
            "tools/cube2a6400.py",
            "tools/reset_stock_isp.c",
            "tools/freekb.c",
            "tools/build_color_reset_pkg.py",
            "tools/build_v5_packages.py",
        ]
        for rel in required:
            self.assertTrue((V5_ROOT / rel).is_file(), f"missing {rel}")

    def test_pack_mod_v2_helpers_and_submenu(self):
        pm = load_module("pack_mod_v2", V5_ROOT / "tools" / "pack_mod_v2.py")
        self.assertEqual(pm.fnv1a_32(b""), 0x811C9DC5)
        tmpl, fix = pm.thumb_abs_template(0x15BB5318, 0x25, 12)
        self.assertEqual(len(tmpl), 12)
        self.assertEqual(fix, 8)
        sub = pm.pack_submenu_table([("LUT 快捷鍵", 0, ["長按 MENU", "長按 C1"])], 0, 8, 0x41)
        magic, n_items, bss_off, _, cfg_off = struct.unpack_from("<IBBHI", sub, 0)
        self.assertEqual(magic, pm.SUBMENU_MAGIC)
        self.assertEqual(n_items, 1)
        self.assertEqual(bss_off, 0)
        self.assertEqual(cfg_off, 0x41)
        smod = pm.pack_smod_v2("TestMod", b"\x00\xbf\x00\xbf", on_off=1, bss_size=8)
        self.assertEqual(smod[:4], b"SMOD")

    def test_gen_data_packs_only(self):
        gd = load_module("gen_data", V5_ROOT / "tools" / "gen_data.py")
        with tempfile.TemporaryDirectory() as td:
            pdir = Path(td) / "lut_packs"
            gd.emit_packs(pdir)
            files = sorted(p.name for p in pdir.glob("*.bin"))
            self.assertEqual(len(files), 4)
            for fn in files:
                blob = (pdir / fn).read_bytes()
                self.assertEqual(len(blob), 40)
                self.assertEqual(blob[:4], b"FSLP")

    def test_cube2a6400_identity_and_demo_pack(self):
        c2a = load_module("cube2a6400", V5_ROOT / "tools" / "cube2a6400.py")
        with tempfile.TemporaryDirectory() as td:
            cube_path = Path(td) / "identity.cube"
            lines = ["TITLE \"Identity\"", "LUT_3D_SIZE 2"]
            for b in (0, 1):
                for g in (0, 1):
                    for r in (0, 1):
                        lines.append(f"{r:.6f} {g:.6f} {b:.6f}")
            cube_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
            size, title, domain_min, domain_max, grid = c2a.parse_cube(cube_path)
            self.assertEqual(size, 2)
            self.assertEqual(title, "Identity")
            self.assertEqual(domain_min, [0.0, 0.0, 0.0])
            self.assertEqual(domain_max, [1.0, 1.0, 1.0])
            self.assertEqual(len(grid), 8)
            out_bin = Path(td) / "identity.bin"
            c2a.convert_single_cube(cube_path, out_bin, "IDENTITY")
            blob = out_bin.read_bytes()
            self.assertEqual(len(blob), 1888)
            self.assertEqual(blob[:4], b"FLUT")

    def test_safe_reset_isp_error_handling_issue32(self):
        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("no host C compiler available")
        harness = r'''
#define HOST_TEST 1
#define section(x) used
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "v5-tab7/mods/safe_reset.c"
#undef section

uint8_t __smod_bss[32];
static uint8_t fake_page[8192];
static char last_log[256];
static int last_log_len = 0;
static int fail_mem_open = 0;
static uint32_t fail_mmap_pgoff = 0xffffffffu;
static int has_vph_snap = 0;
static int has_lut_cb = 0;
static int delegated_reset_calls = 0;
static int delegated_reset_result = 0;
static int table_mappings = 0;

int host_invoke_lut_reset(uint32_t fn) {
    assert(fn == 0x00200005u);
    delegated_reset_calls++;
    return delegated_reset_result;
}

long host_sc3(long n, long a, long b, long c) {
    (void)b;
    if (n == 5) { /* open */
        const char *p = (const char *)a;
        if (strcmp(p, LUT_RESET_LOCK_PATH) == 0) return 16;
        if (strcmp(p, "/dev/mem") == 0) return fail_mem_open ? -1 : 10;
        if (strcmp(p, "/usr/lib/libObj.so") == 0) return 11;
        if (strcmp(p, "/tmp_bt/mods/safe_reset.log") == 0) return 12;
        if (strcmp(p, "/tmp_bt/mods/vph_stock.bin") == 0) return has_vph_snap ? 13 : -1;
        if (strcmp(p, "/tmp_bt/mods/lut_poff.ptr") == 0) return has_lut_cb ? 14 : -1;
        return -1;
    }
    if (n == 19) return (a == 11) ? 20862756L : 0; /* lseek */
    if (n == 3) { /* read */
        if (a == 13) {
            uint32_t rec[7] = { STOCK_SNAP_MAGIC, 0x11112222u, 2, 3, 4, 5, 0x00000001u };
            memcpy((void *)b, rec, sizeof(rec));
            return (long)sizeof(rec);
        }
        if (a == 14) {
            uint32_t rec[3] = { LUT_RESTORE_MAGIC, 0x00200001u, 0x00200005u };
            memcpy((void *)b, rec, sizeof(rec));
            return (long)sizeof(rec);
        }
        return 0;
    }
    if (n == 4 && a == 12) { /* write log */
        last_log_len = (c < (long)sizeof(last_log) - 1) ? (int)c : (int)sizeof(last_log) - 1;
        memcpy(last_log, (const void *)b, (size_t)last_log_len);
        last_log[last_log_len] = '\0';
        return c;
    }
    if (n == 10) return -1; /* unlink */
    return 0;
}

long host_sc6(long n, long a, long b, long c, long d, long e, long f) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
    if (n == 192) { /* mmap2 */
        table_mappings++;
        if ((uint32_t)f == fail_mmap_pgoff) return -1;
        memset(fake_page, 0, sizeof(fake_page));
        if ((uint32_t)f == (PA_2021.fc_gamma_pa >> 12)) {
            memcpy(fake_page + (PA_2021.fc_gamma_pa & 0xfffu), FC_GAMMA_STOCK, sizeof(FC_GAMMA_STOCK));
        }
        return (long)(uintptr_t)fake_page;
    }
    return 0;
}

int main(void) {
    /* 1. All 7 ISP tables succeed, VPH N/A -> SAFE_RESET_OK */
    SR->cfg_opt = 0;
    fail_mem_open = 0; fail_mmap_pgoff = 0xffffffffu; has_vph_snap = 0;
    safe_reset_cfg(0);
    assert(strncmp(last_log, "SAFE_RESET_OK cine=2 vph=2 isp=1 lcb=2 rm=00\n", 45) == 0);

    /* 2. Single write_table failure (color_b2_pa) -> restore_stock_isp fails -> SAFE_RESET_FAIL */
    fail_mmap_pgoff = PA_2021.color_b2_pa >> 12;
    safe_reset_cfg(0);
    assert(strncmp(last_log, "SAFE_RESET_FAIL cine=2 vph=2 isp=0 lcb=2 rm=00\n", 47) == 0);

    /* 3. refadr0 8KB mmap failure -> restore_stock_isp fails -> SAFE_RESET_FAIL */
    fail_mmap_pgoff = PA_2021.refadr0_pa >> 12;
    safe_reset_cfg(0);
    assert(strncmp(last_log, "SAFE_RESET_FAIL cine=2 vph=2 isp=0 lcb=2 rm=00\n", 47) == 0);

    /* 4. VPH succeeds while ISP fails -> SAFE_RESET_PARTIAL */
    has_vph_snap = 1;
    fail_mmap_pgoff = PA_2021.color_b2_pa >> 12;
    safe_reset_cfg(0);
    assert(strncmp(last_log, "SAFE_RESET_PARTIAL cine=2 vph=1 isp=0 lcb=2 rm=00\n", 50) == 0);

    /* 5. Both ISP and VPH succeed -> SAFE_RESET_OK */
    fail_mmap_pgoff = 0xffffffffu;
    safe_reset_cfg(0);
    assert(strncmp(last_log, "SAFE_RESET_OK cine=2 vph=1 isp=1 lcb=2 rm=00\n", 45) == 0);

    /* 6. /dev/mem open fails with VPH snapshot present -> SAFE_RESET_FAIL (vph=0, isp=0) */
    fail_mem_open = 1;
    safe_reset_cfg(0);
    assert(strncmp(last_log, "SAFE_RESET_FAIL cine=2 vph=0 isp=0 lcb=2 rm=00\n", 47) == 0);

    /* A registered FilmSimLUT owns ISP writes, including when its restore fails. */
    has_lut_cb = 1;
    has_vph_snap = 0;
    fail_mem_open = 0;
    table_mappings = 0;
    safe_reset_cfg(0);
    assert(delegated_reset_calls == 1 && table_mappings == 0);
    assert(strcmp(last_log, "SAFE_RESET_FAIL cine=2 vph=2 isp=0 lcb=0 rm=00\n") == 0);
    delegated_reset_result = 1;
    safe_reset_cfg(0);
    assert(delegated_reset_calls == 2 && table_mappings == 0);
    assert(strcmp(last_log, "SAFE_RESET_OK cine=2 vph=2 isp=1 lcb=1 rm=00\n") == 0);

    puts("ISSUE32_HOST_TESTS_OK");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "test_sr.c"
            exe = Path(td) / "test_sr"
            src.write_text(harness, encoding="utf-8")
            subprocess.run([cc, "-I", str(REPO_ROOT), str(src), "-o", str(exe)], check=True)
            res = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("ISSUE32_HOST_TESTS_OK", res.stdout)

    def test_display_cal_worker_timeout_lifecycle_issue33(self):
        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("no host C compiler available")
        harness = r'''
#define HOST_TEST 1
#define section(x) used
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "v5-tab7/mods/display_cal.c"
#undef section

uint8_t __smod_bss[128];
static char last_log[256];
static int spawn_cnt = 0;
static int auto_exit_on_sleep = 0;

int host_spawn_worker(void *(*entry)(void *)) {
    (void)entry;
    spawn_cnt++;
    return 0;
}

long host_sc3(long n, long a, long b, long c) {
    if (n == 162) { /* nanosleep */
        if (auto_exit_on_sleep && __atomic_load_n(&DC->stop_worker, __ATOMIC_ACQUIRE)) {
            __atomic_store_n(&DC->worker_alive, 0u, __ATOMIC_RELEASE);
        }
        return 0;
    }
    if (n == 5) return 20;
    if (n == 4 && a == 20) {
        size_t k = (c < (long)sizeof(last_log) - 1) ? (size_t)c : sizeof(last_log) - 1;
        memcpy(last_log, (const void *)b, k);
        last_log[k] = '\0';
        return c;
    }
    return 0;
}

long host_sc6(long n, long a, long b, long c, long d, long e, long f) {
    (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
    return -1;
}

int main(void) {
    memset(__smod_bss, 0, sizeof(__smod_bss));

    /* 1. Start worker -> normal stop -> restart cleanly */
    auto_exit_on_sleep = 1;
    assert(ensure_worker(DC) == 1);
    assert(spawn_cnt == 1 && DC->worker_started == 1 && DC->worker_alive == 1);
    assert(stop_worker_sync(DC) == 1);
    assert(DC->worker_started == 0 && DC->stop_worker == 0 && DC->worker_alive == 0);
    assert(ensure_worker(DC) == 1);
    assert(spawn_cnt == 2);

    /* 2. Stop timeout: worker stays alive -> stop_worker=1 & worker_started=1 preserved */
    auto_exit_on_sleep = 0;
    assert(stop_worker_sync(DC) == 0);
    assert(DC->worker_started == 1 && DC->stop_worker == 1 && DC->worker_alive == 1);
    assert(strncmp(last_log, "dcal_stop_to", 12) == 0);

    /* 3. Re-enable while stalled worker is still alive -> refused, no duplicate thread */
    assert(ensure_worker(DC) == 0);
    assert(spawn_cnt == 2);
    assert(DC->worker_started == 1 && DC->stop_worker == 1);
    assert(strncmp(last_log, "dcal_wk_busy", 12) == 0);

    /* 4. Stalled worker finally exits -> next ensure_worker reclaims and spawns */
    __atomic_store_n(&DC->worker_alive, 0u, __ATOMIC_RELEASE);
    assert(ensure_worker(DC) == 1);
    assert(spawn_cnt == 3);
    assert(DC->worker_started == 1 && DC->stop_worker == 0 && DC->worker_alive == 1);

    puts("ISSUE33_HOST_TESTS_OK");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "test_dc.c"
            exe = Path(td) / "test_dc"
            src.write_text(harness, encoding="utf-8")
            subprocess.run([cc, "-I", str(REPO_ROOT), str(src), "-o", str(exe)], check=True)
            res = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("ISSUE33_HOST_TESTS_OK", res.stdout)

    def test_shutter_sound_status_uses_passthrough(self):
        core_src = (V5_ROOT / "mlv2" / "core_qemu.c").read_text(encoding="utf-8")
        submenu = core_src.split("static int core_before_enter(", 1)[1]
        row = submenu.split("if (idx == 1u) {", 1)[1].split("if (!m->enabled && m->folder[0])", 1)[0]
        self.assertIn("m->sub_vals[0] = m->enabled && m->sub_vals[0] < 3u ? 3u : 0u;", row)
        self.assertIn("if (!m->enabled) {\n                    toggle(m);", row)
        self.assertIn("sync_sub_config(m);", row)
        self.assertIn("call_entry(m->addr + m->sub_cfg_off, 2);", row)
        self.assertIn('ml_log("ss_pass"', row)
        self.assertIn("refresh_rows(c, menu, 0);\n                return 0;", row)

    def test_film_sim_color_math(self):
        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("no host C compiler available")
        harness = r'''
#include "v5-tab7/mods/film_sim_color_math.h"
#include <assert.h>
#include <string.h>

int main(void) {
    const int16_t identity[9] = {1024, 0, 0, 0, 1024, 0, 0, 0, 1024};
    const int16_t gray[9] = {218, 732, 74, 218, 732, 74, 218, 732, 74};
    const int16_t balanced[9] = {1070, 0, 0, 0, 1050, 0, 0, 0, 950};
    int16_t result[9];

    for (int v = 0; v < 1024; ++v)
        assert(adjust_tone_10(v, 0, 0, 0) == v);
    assert(adjust_tone_10(768, 2, 0, 0) == 800);
    assert(adjust_tone_10(256, 0, 2, 0) == 288);
    assert(adjust_tone_10(768, 0, 0, -2) == 736);

    for (int i = 0; i < 4; ++i)
        assert(blend_val(0, 1024, i) == 1024 - 256 * i);
    tune_matrix9(identity, gray, 0, 3, 0, 0, result);
    assert(memcmp(result, gray, sizeof result) == 0);
    tune_matrix9(identity, identity, 0, 0, 2, -1, result);
    assert(memcmp(result, balanced, sizeof result) == 0);
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as td:
            exe = Path(td) / "test_color_math"
            subprocess.run(
                [cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(REPO_ROOT),
                 "-x", "c", "-", "-o", str(exe)],
                input=harness, text=True, check=True, timeout=30,
            )
            subprocess.run([str(exe)], check=True, timeout=10)

    def test_film_sim_poweroff_blocks_pending_and_inflight_writes(self):
        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("no host C compiler available")
        harness = r'''
#define HOST_TEST 1
#define section(x) used
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "v5-tab7/mods/film_sim_tab7.c"
#undef section

uint8_t __smod_bss[45056] __attribute__((aligned(16)));
void live_orig_cs_action(void *v, int a) { (void)v; (void)a; }
void live_orig_cs_open(void *v, int a) { (void)v; (void)a; }
void live_orig_cs_exit(void *v) { (void)v; }
int  live_orig_style_to_menu_id(void *v, int s, int b) { (void)v; (void)s; (void)b; return 0; }
int  live_orig_cs_boot_enable(void *v) { (void)v; return 1; }

static uint8_t pg_ec[4096], pg_fc[4096], pg_a0[4096], pg_b2[4096], pg_ref0[4096], pg_ref1[4096];
static volatile int g_poff_cb_present = 0;
static volatile int g_fail_mem_open = 0;
static int debounce_shutdown = 0;
static int skip_sleep = 0;
static int fail_b2 = 0;
static int shutdown_marker = 0;
static int reset_lock_present = 0;
static int fail_publish = 0;
static int saw_debounce = 0;
static int isp_writes = 0;
static int lock_ready = 0;

static void reset_isp_dram_to_stock(void) {
    const struct isp_pa_set *p = &ISP_PROFILES[0];
    memset(pg_ec, 0, sizeof(pg_ec));
    memset(pg_fc, 0, sizeof(pg_fc));
    memset(pg_a0, 0, sizeof(pg_a0));
    memset(pg_b2, 0, sizeof(pg_b2));
    memset(pg_ref0, 0, sizeof(pg_ref0));
    memset(pg_ref1, 0, sizeof(pg_ref1));
    memcpy(pg_ec + (p->ec_gamma_pa & 0xfffu), EC_GAMMA_STOCK, sizeof(EC_GAMMA_STOCK));
    memcpy(pg_fc + (p->fc_gamma_pa & 0xfffu), FC_GAMMA_STOCK, sizeof(FC_GAMMA_STOCK));
    memcpy(pg_a0 + (p->color_a0_pa & 0xfffu), COLOR_A0_STOCK, sizeof(COLOR_A0_STOCK));
    memcpy(pg_a0 + (p->color_a1_pa & 0xfffu), COLOR_A1_STOCK, sizeof(COLOR_A1_STOCK));
    memcpy(pg_b2 + (p->color_b2_pa & 0xfffu), COLOR_B2_STOCK, sizeof(COLOR_B2_STOCK));
    uint16_t cc_off = 0xffffu;
    memcpy(pg_a0 + (p->cc_tuning_pa & 0xfffu), &cc_off, 2);
}

static uint16_t read_dram_fc32(void) {
    const struct isp_pa_set *p = &ISP_PROFILES[0];
    uint16_t v = 0;
    memcpy(&v, pg_fc + (p->fc_gamma_pa & 0xfffu) + 32u * 2u, 2);
    return v;
}

static uint16_t read_dram_cc(void) {
    const struct isp_pa_set *p = &ISP_PROFILES[0];
    uint16_t v = 0;
    memcpy(&v, pg_a0 + (p->cc_tuning_pa & 0xfffu), 2);
    return v;
}

long host_sc3(long n, long a, long b, long c) {
    (void)b; (void)c;
    if (n == 5) {
        const char *p = (const char *)a;
        if (strcmp(p, "/dev/mem") == 0) return g_fail_mem_open ? -1 : 42;
        if (strcmp(p, LUT_RESTORE_PATH ".new") == 0) return 43;
        return -1;
    }
    if (n == 4 && a == 43) return c;
    if (n == 38) {
        if (fail_publish) return -1;
        assert(strcmp((const char *)b, LUT_RESTORE_PATH) == 0);
        g_poff_cb_present = 1;
        return 0;
    }
    if (n == 33) {
        return (strcmp((const char *)a, LUT_RESET_LOCK_PATH) == 0 ? reset_lock_present : shutdown_marker)
            ? 0 : -1;
    }
    if (n == 10) {
        if (strcmp((const char *)a, "/tmp_bt/mods/lut_poff.ptr") == 0) g_poff_cb_present = 0;
        return 0;
    }
    if (n == 162) {
        const struct timespec *req = (const struct timespec *)a;
        if (debounce_shutdown && req->tv_nsec == 35000000L) {
            saw_debounce++;
            live_poweroff_restore();
        } else if (!skip_sleep) {
            nanosleep(req, NULL);
        }
        return 0;
    }
    return 0;
}

long host_sc6(long n, long a, long b, long c, long d, long e, long f) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
    if (n != 192) return 0;
    if (c == 3) isp_writes++;
    const struct isp_pa_set *p = &ISP_PROFILES[0];
    uint32_t pg = (uint32_t)f;
    if (pg == (p->ec_gamma_pa >> 12)) return (long)(uintptr_t)pg_ec;
    if (pg == (p->fc_gamma_pa >> 12)) return (long)(uintptr_t)pg_fc;
    if (pg == (p->color_a0_pa >> 12)) return (long)(uintptr_t)pg_a0;
    if (pg == (p->color_b2_pa >> 12)) return fail_b2 ? -1 : (long)(uintptr_t)pg_b2;
    if (pg == (p->refadr0_pa >> 12)) return (long)(uintptr_t)pg_ref0;
    if (pg == ((p->refadr0_pa >> 12) + 1u)) return (long)(uintptr_t)pg_ref1;
    return -1;
}

static void *lock_holder(void *arg) {
    (void)arg;
    while (__sync_lock_test_and_set(&LS->isp_lock, 1u)) lut_msleep(1u);
    __atomic_store_n(&lock_ready, 1, __ATOMIC_RELEASE);
    /* Simulate an in-flight apply_preset holding isp_lock for 25ms (> legacy 5ms spin limit). */
    lut_msleep(25u);
    /* Write a LUT value right before releasing lock (worst-case race before power-off restore). */
    const struct isp_pa_set *p = &ISP_PROFILES[0];
    uint16_t lut_fc32 = LIVE_FC[0][32];
    uint16_t cc_on = 0x0000u;
    memcpy(pg_fc + (p->fc_gamma_pa & 0xfffu) + 32u * 2u, &lut_fc32, 2);
    memcpy(pg_a0 + (p->cc_tuning_pa & 0xfffu), &cc_on, 2);
    __atomic_store_n(&LS->keep_active, 1u, __ATOMIC_RELEASE);
    __sync_lock_release(&LS->isp_lock);
    return NULL;
}

static void start_lut(void) {
    memset(__smod_bss, 0, sizeof(__smod_bss));
    g_poff_cb_present = 0;
    reset_isp_dram_to_stock();
    load_default_pack(LS);
    LS->isp_profile = 1u;
    LS->cursor = 1u;
    apply_preset(LS, 0);
    assert(read_dram_fc32() != FC_GAMMA_STOCK[32]);
    assert(read_dram_cc() == 0u && g_poff_cb_present && LS->isp_dirty);
}

static void assert_stock(void) {
    assert(read_dram_fc32() == FC_GAMMA_STOCK[32]);
    assert(read_dram_cc() == 0xffffu);
    assert(LS->keep_active == 0u && LS->isp_dirty == 0u);
}

int main(void) {
    for (int iter = 0; iter < 20; iter++) {
        start_lut();
        LS->cursor = 3u;
        LS->pending_seq++;
        debounce_shutdown = 1;
        isp_worker_thread(NULL);
        debounce_shutdown = 0;
        assert_stock();
        assert(LS->powering_off && !g_poff_cb_present);
        apply_preset(LS, 0);
        assert_stock();
    }
    assert(saw_debounce == 20);

    for (int iter = 0; iter < 20; iter++) {
        start_lut();
        lock_ready = 0;
        pthread_t th;
        assert(pthread_create(&th, NULL, lock_holder, NULL) == 0);
        while (!__atomic_load_n(&lock_ready, __ATOMIC_ACQUIRE)) lut_msleep(1u);
        live_poweroff_restore();
        pthread_join(th, NULL);
        assert_stock();
        assert(!g_poff_cb_present);
    }

    start_lut();
    LS->isp_lock = 1u;
    skip_sleep = 1;
    int before = isp_writes;
    live_poweroff_restore();
    assert(isp_writes == before && g_poff_cb_present);
    skip_sleep = 0;
    LS->isp_lock = 0u;
    g_fail_mem_open = 1;
    live_poweroff_restore();
    assert(g_poff_cb_present);
    g_fail_mem_open = 0;
    fail_b2 = 1;
    live_poweroff_restore();
    assert(g_poff_cb_present && LS->isp_dirty);
    fail_b2 = 0;
    live_poweroff_restore();
    assert_stock();
    assert(!g_poff_cb_present);

    start_lut();
    LS->pending_seq++;
    assert(live_reset_restore());
    assert(!LS->powering_off && g_poff_cb_present);
    apply_preset(LS, 1);
    assert_stock();
    apply_preset(LS, 0);
    assert(LS->isp_dirty && read_dram_cc() == 0u);

    memset(__smod_bss, 0, sizeof(__smod_bss));
    reset_isp_dram_to_stock();
    load_default_pack(LS);
    LS->isp_profile = 1u;
    LS->cursor = 1u;
    fail_publish = 1;
    before = isp_writes;
    apply_preset(LS, 0);
    assert(isp_writes == before);
    fail_publish = 0;
    reset_lock_present = 1;
    apply_preset(LS, 0);
    assert(isp_writes == before);
    reset_lock_present = 0;
    shutdown_marker = 1;
    apply_preset(LS, 0);
    assert(isp_writes == before);

    shutdown_marker = 0;
    start_lut();
    assert(live_reset_restore());
    fail_b2 = 1;
    assert(!live_reset_restore() && LS->isp_dirty);
    fail_b2 = 0;
    assert(live_poweroff_restore() == 1);
    assert_stock();

    start_lut();
    LS->dyn_pa = ISP_PROFILES[0];
    LS->dyn_pa.refadr0_pa = 0u;
    LS->isp_profile = 3u;
    assert(!live_reset_restore() && LS->isp_dirty && read_dram_cc() == 0xffffu);
    LS->isp_profile = 0xffu;
    before = isp_writes;
    assert(!live_reset_restore() && LS->isp_dirty && isp_writes == before);

    puts("POWEROFF_RESTORE_OK");
    return 0;
}

'''
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "test_poff_race.c"
            exe = Path(td) / "test_poff_race"
            src.write_text(harness, encoding="utf-8")
            subprocess.run(
                [cc, "-O2", "-pthread", "-Wno-int-to-pointer-cast", "-Wno-unused-function",
                 "-I", str(REPO_ROOT), "-I", str(V5_ROOT / "mods"), str(src), "-o", str(exe)],
                check=True,
            )
            res = subprocess.run([str(exe)], check=True, capture_output=True, text=True, timeout=15)
            self.assertIn("POWEROFF_RESTORE_OK", res.stdout)

    def test_shutter_sound_poweroff_retry_semantics(self):
        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("no host C compiler available")
        harness = r'''
#define HOST_TEST 1
#define section(x) used
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "v5-tab7/mods/shutter_sound.c"
#undef section

uint8_t __smod_bss[32] __attribute__((aligned(16)));
int ss_original_sound_check(void *a, uint32_t b) { (void)a; (void)b; return 0; }


static int g_cb_present = 1;
static int g_cb_calls = 0;
static int success_on_call = 0;
static int expect_at_forward = 0;
static int cb_timeout = 0;
static int legacy_cb = 0;
static int marker_written = 0;

uint32_t ss_original_event_push(void *a, void *b, uint32_t c) {
    (void)a; (void)b; (void)c;
    assert(g_cb_calls == expect_at_forward);
    return 0;
}

int host_invoke_poff_cb(uint32_t fn) {
    assert(fn == 0x00123451u && marker_written);
    g_cb_calls++;
    if (cb_timeout) return -1;
    if (g_cb_calls != success_on_call) return 0;
    g_cb_present = 0;
    return 1;
}

void host_invoke_legacy_poff_cb(uint32_t fn) {
    assert(fn == 0x00123451u && marker_written);
    g_cb_calls++;
}

long host_sc3(long n, long a, long b, long c) {
    (void)c;
    if (n == 5) {
        if (strcmp((const char *)a, LUT_SHUTDOWN_PATH) == 0) {
            marker_written = 1;
            return 76;
        }
        if (strcmp((const char *)a, LUT_RESTORE_PATH) == 0) return g_cb_present ? 77 : -1;
        return -1;
    }
    if (n == 3 && a == 77) {
        uint32_t rec[3] = { LUT_RESTORE_MAGIC, 0x00123451u, 0x00123455u };
        size_t size = legacy_cb ? 8u : sizeof(rec);
        assert((size_t)c >= size);
        memcpy((void *)b, rec, size);
        return (long)size;
    }
    if (n == 10 && strcmp((const char *)a, "/tmp_bt/mods/lut_poff.ptr") == 0) {
        g_cb_present = 0;
    }
    return 0;
}

long host_sc5(long n, long a, long b, long c, long d, long e) {
    (void)n; (void)a; (void)b; (void)c; (void)d; (void)e;
    return 0;
}

int main(void) {
    uint32_t ev_poff[4] = { 0u, 0x15010012u, 0u, 0u };
    expect_at_forward = 2;
    success_on_call = 2;
    ss_event_hook(NULL, ev_poff, 1);
    assert(!g_cb_present);
    ss_event_hook(NULL, ev_poff, 1);

    g_cb_present = 1;
    cb_timeout = 1;
    expect_at_forward = 3;
    ss_event_hook(NULL, ev_poff, 1);
    assert(g_cb_present);
    cb_timeout = 0;
    legacy_cb = 1;
    expect_at_forward = 4;
    ss_event_hook(NULL, ev_poff, 1);

    puts("SS_POWEROFF_RETRY_OK");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "test_ss_poff.c"
            exe = Path(td) / "test_ss_poff"
            src.write_text(harness, encoding="utf-8")
            # Match build_tab7.sh. The host harness does not link embedded PCM data.
            subprocess.run(
                [cc, "-O2", "-DSS_EXTERNAL_PCM", "-Wno-unused-function",
                 "-I", str(REPO_ROOT), str(src), "-o", str(exe)],
                check=True,
            )
            res = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("SS_POWEROFF_RETRY_OK", res.stdout)

    def test_safe_reset_preserves_unit_stock_matrix(self):
        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("no host C compiler available")
        harness = r'''
#define HOST_TEST 1
#define section(x) used
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "v5-tab7/mods/safe_reset.c"
#undef section

uint8_t __smod_bss[32];
int host_invoke_lut_reset(uint32_t fn) { (void)fn; assert(0); return 0; }
static uint8_t fake_fc_page[4096], fake_a0_page[4096], fake_b2_page[4096], fake_other[8192];
static uint8_t stock_mat_file[64];
static int has_stock_mat_file = 0;

static void build_stock_mat_blob(const int16_t a0[9], const int16_t a1[9], const int16_t b2[9], int corrupt_crc) {
    memset(stock_mat_file, 0, sizeof(stock_mat_file));
    stock_mat_file[0] = 'S'; stock_mat_file[1] = 'M'; stock_mat_file[2] = 'A'; stock_mat_file[3] = 'T';
    for (int i = 0; i < 9; i++) {
        uint16_t v0 = (uint16_t)a0[i], v1 = (uint16_t)a1[i], v2 = (uint16_t)b2[i];
        stock_mat_file[4 + i * 2]  = (uint8_t)(v0 & 0xffu); stock_mat_file[5 + i * 2]  = (uint8_t)(v0 >> 8);
        stock_mat_file[22 + i * 2] = (uint8_t)(v1 & 0xffu); stock_mat_file[23 + i * 2] = (uint8_t)(v1 >> 8);
        stock_mat_file[40 + i * 2] = (uint8_t)(v2 & 0xffu); stock_mat_file[41 + i * 2] = (uint8_t)(v2 >> 8);
    }
    uint32_t h = fnv1a_32(stock_mat_file, 60u) ^ (corrupt_crc ? 1u : 0u);
    stock_mat_file[60] = (uint8_t)(h & 0xffu); stock_mat_file[61] = (uint8_t)((h >> 8) & 0xffu);
    stock_mat_file[62] = (uint8_t)((h >> 16) & 0xffu); stock_mat_file[63] = (uint8_t)((h >> 24) & 0xffu);
}

long host_sc3(long n, long a, long b, long c) {
    (void)c;
    if (n == 5) {
        const char *p = (const char *)a;
        if (strcmp(p, LUT_RESET_LOCK_PATH) == 0) return 16;
        if (strcmp(p, "/dev/mem") == 0) return 10;
        if (strcmp(p, "/usr/lib/libObj.so") == 0) return 11;
        if (strcmp(p, "/tmp/a6400-stock-mat.bin") == 0) return has_stock_mat_file ? 15 : -1;
        return -1;
    }
    if (n == 19) return (a == 11) ? 20862756L : 0;
    if (n == 3 && a == 15) {
        memcpy((void *)b, stock_mat_file, sizeof(stock_mat_file));
        return (long)sizeof(stock_mat_file);
    }
    return 0;
}

long host_sc6(long n, long a, long b, long c, long d, long e, long f) {
    (void)a; (void)b; (void)c; (void)d; (void)e;
    if (n == 192) {
        if ((uint32_t)f == (PA_2021.fc_gamma_pa >> 12)) return (long)(uintptr_t)fake_fc_page;
        if ((uint32_t)f == (PA_2021.color_a0_pa >> 12)) return (long)(uintptr_t)fake_a0_page;
        if ((uint32_t)f == (PA_2021.color_b2_pa >> 12)) return (long)(uintptr_t)fake_b2_page;
        return (long)(uintptr_t)fake_other;
    }
    return 0;
}

int main(void) {
    memset(fake_fc_page, 0, sizeof(fake_fc_page));
    memcpy(fake_fc_page + (PA_2021.fc_gamma_pa & 0xfffu), FC_GAMMA_STOCK, sizeof(FC_GAMMA_STOCK));

    int16_t unit_a0[9] = {1267, -210, -15, 62, 1116, -154, 30, -251, 1260};
    int16_t unit_a1[9] = {1175, -205, 68, 43, 1134, -153, 16, -236, 1243};
    int16_t unit_b2[9] = {1030, -88, 88, 51, 1024, -51, 48, -289, 1264};

    /* 1. Valid per-unit snapshot is restored instead of hardcoded 1241 */
    build_stock_mat_blob(unit_a0, unit_a1, unit_b2, 0);
    has_stock_mat_file = 1;
    SR->cfg_opt = 0;
    safe_reset_cfg(0);
    int16_t got_a0[9], got_b2[9];
    memcpy(got_a0, fake_a0_page + (PA_2021.color_a0_pa & 0xfffu), sizeof(got_a0));
    memcpy(got_b2, fake_b2_page + (PA_2021.color_b2_pa & 0xfffu), sizeof(got_b2));
    assert(got_a0[0] == 1267 && got_b2[0] == 1030);

    /* 2. Corrupted FNV-1a snapshot safely falls back to built-in COLOR_A0_STOCK (1241) */
    build_stock_mat_blob(unit_a0, unit_a1, unit_b2, 1);
    safe_reset_cfg(0);
    memcpy(got_a0, fake_a0_page + (PA_2021.color_a0_pa & 0xfffu), sizeof(got_a0));
    assert(got_a0[0] == COLOR_A0_STOCK[0]);

    puts("SAFE_RESET_UNIT_MAT_OK");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "test_sr_mat.c"
            exe = Path(td) / "test_sr_mat"
            src.write_text(harness, encoding="utf-8")
            subprocess.run([cc, "-I", str(REPO_ROOT), str(src), "-o", str(exe)], check=True)
            res = subprocess.run([str(exe)], check=True, capture_output=True, text=True)
            self.assertIn("SAFE_RESET_UNIT_MAT_OK", res.stdout)

    def test_issue34_shutter_passthrough_and_poweroff_race(self):
        """Issue #34: latch power-off before restoring the stock ISP during debounce."""
        lut_src = (V5_ROOT / "mods" / "film_sim_tab7.c").read_text(encoding="utf-8")
        callback = lut_src.split("static int live_poweroff_restore(void) {", 1)[1]
        latch = "__atomic_store_n(&LS->powering_off, 1u, __ATOMIC_RELEASE)"
        self.assertIn(latch, callback.split("restore_live_isp(0)", 1)[0])

        cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not cc:
            self.skipTest("No host C compiler available")
        harness = r'''
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

typedef struct {
    volatile uint32_t pending_seq;
    volatile uint32_t applied_seq;
    volatile uint32_t isp_lock;
    volatile uint32_t poweroff_latched;
    volatile uint32_t keep_active;
    volatile uint32_t worker_in_debounce;
    volatile uint32_t stop_test;
    volatile uint32_t sim_isp_val; /* 0x4d9 = stock, 0x777 = LUT */
} state_t;

static state_t S;

static void apply_preset_sim(state_t *s) {
    while (__sync_lock_test_and_set(&s->isp_lock, 1u)) usleep(50);
    if (__atomic_load_n(&s->poweroff_latched, __ATOMIC_ACQUIRE)) {
        __sync_lock_release(&s->isp_lock);
        return;
    }
    s->sim_isp_val = 0x777u;
    __atomic_store_n(&s->keep_active, 1u, __ATOMIC_RELEASE);
    __sync_lock_release(&s->isp_lock);
}

static void poweroff_restore_sim(state_t *s) {
    __atomic_store_n(&s->poweroff_latched, 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&s->keep_active, 0u, __ATOMIC_RELEASE);
    while (__sync_lock_test_and_set(&s->isp_lock, 1u)) usleep(50);
    uint32_t p = __atomic_load_n(&s->pending_seq, __ATOMIC_ACQUIRE);
    __atomic_store_n(&s->applied_seq, p, __ATOMIC_RELEASE);
    s->sim_isp_val = 0x4d9u;
    __sync_lock_release(&s->isp_lock);
}

static void *worker_fn(void *arg) {
    state_t *s = (state_t *)arg;
    while (!__atomic_load_n(&s->stop_test, __ATOMIC_ACQUIRE)) {
        if (__atomic_load_n(&s->poweroff_latched, __ATOMIC_ACQUIRE)) {
            usleep(500);
            continue;
        }
        uint32_t p = __atomic_load_n(&s->pending_seq, __ATOMIC_ACQUIRE);
        uint32_t a = __atomic_load_n(&s->applied_seq, __ATOMIC_ACQUIRE);
        if (p != a) {
            __atomic_store_n(&s->worker_in_debounce, 1u, __ATOMIC_RELEASE);
            while (__atomic_load_n(&s->worker_in_debounce, __ATOMIC_ACQUIRE)) usleep(50);
            if (__atomic_load_n(&s->poweroff_latched, __ATOMIC_ACQUIRE)) continue;
            p = __atomic_load_n(&s->pending_seq, __ATOMIC_ACQUIRE);
            apply_preset_sim(s);
            __atomic_store_n(&s->applied_seq, p, __ATOMIC_RELEASE);
            continue;
        }
        usleep(200);
    }
    return NULL;
}

int main(void) {
    for (int iter = 0; iter < 20; iter++) {
        S = (state_t){0};
        S.sim_isp_val = 0x777u;
        pthread_t th;
        assert(pthread_create(&th, NULL, worker_fn, &S) == 0);
        __atomic_add_fetch(&S.pending_seq, 1u, __ATOMIC_SEQ_CST);
        while (!__atomic_load_n(&S.worker_in_debounce, __ATOMIC_ACQUIRE)) usleep(50);
        /* Trigger poweroff restore right inside the debounce window! */
        poweroff_restore_sim(&S);
        __atomic_store_n(&S.worker_in_debounce, 0u, __ATOMIC_RELEASE);
        usleep(10000); /* wait well past debounce end */
        assert(S.sim_isp_val == 0x4d9u);
        assert(S.keep_active == 0u);
        __atomic_store_n(&S.stop_test, 1u, __ATOMIC_RELEASE);
        pthread_join(th, NULL);
    }
    puts("ISSUE34_HOST_TESTS_OK");
    return 0;
}
'''
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "test_i34.c"
            exe = Path(td) / "test_i34"
            src.write_text(harness, encoding="utf-8")
            subprocess.run([cc, "-pthread", str(src), "-o", str(exe)], check=True)
            res = subprocess.run([str(exe)], check=True, capture_output=True, text=True, timeout=15)
            self.assertIn("ISSUE34_HOST_TESTS_OK", res.stdout)


if __name__ == "__main__":
    unittest.main()

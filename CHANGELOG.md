# 更新日誌（Changelog）

本文件記錄 **A6400 Extra-Menu** 各版本在 Sony ILCE-6400 / ILCE-6100 實機與主機端的功能演進、效能調校、重大問題修復與驗證紀錄。

> **🧭 三條官方發佈路線**：
> - **`V x.xx`（全功能正式主線）**：收錄完整 Tab 7 全模組（最新：`V5.5.1-Hotfix`）。
> - **`V Test`（實驗嘗鮮分支）**：前沿高風險功能試作 Pre-release（最新：`V.Test 2`）。
> - **`V Lite`（純 LUT 精簡線）**：只保留膠片模擬 LUT 相關模組，**後續僅更新與 LUT 膠片模擬相關的項目**（首發：`V Lite V1` / `v.lite-1`）。

---

## [V Lite V1] (`v.lite-1`) - 2026-12-15（🪶 全新「純膠片模擬 LUT 精簡線」首發！核心包瘦身 53.7%，僅 `93,346 B`）

- **純粹聚焦膠片模擬 LUT（極致精簡 4 模組）**：
  - 僅收錄 `FilmSimLUT.mod`（內建 10 款膠片＋SD 卡 `/A6400/LUT/*.bin`＋原廠透明 `ViewCreativeStyle` 7 格滾輪＋WBI 關機再開機鎖死修復）、`SD_LUT_Pack.mod`（濾鏡包切換）、`LutSwipe_2019/2021.mod`（拍攝畫面右側左滑直喚原廠 LUT 滾輪）與 `SafeReset.mod`（一鍵還原原廠 ISP 色彩）。
  - 完整移除雙重曝光（`DoubleExp` + `dexp_worker.elf`）、快門音效（`ShutterSound` + 3 個 `.pcm` 檔）、10-bit 4:2:2（`Cine422`）、5GHz Wi-Fi、60fps 螢幕、靜音快門解鎖、螢幕校色（`DisplayCal`）、性能優化（`PerfFix`）與選單觸控，零多餘背景行程與音效干擾。
  - 保留 **Option A 拔卡回原廠 / `A6400_OFF` 急停**、**BootGuard 雙次熔斷保護**與 **2019／2021 自動判別與未知版本安全降級**。
- **建置資訊**：`package_id = 5874e23e8244ab91`，`a6400-film-boot-v15.tar = 93,346 B`（`91.16 KiB`），`bootstrap_sha256 = 1391f367a4d91f21...`。

---

## [V5.5.1-Hotfix] - 2026-12-14（🙏 致歉並緊急修復 WBI 關機再開機 LUT 鎖死 Bug ＋ 新增「右滑喚出原廠 LUT 滾輪」手勢 ＋ 精簡移除分頁圖示外觀）

- **🙏 誠摯致歉**：先前 `V5.4.6-SKer` 與 `V5.5.0-SELDv1` 引入的關機還原機制未處理 Sony A6400 關機再開機之 **WBI 休眠熱喚醒（Suspend-to-RAM）** 狀態，造成關機後再開機時記憶體內仍殘留 `LS->powering_off = 1` 與 `/tmp_bt/mods/lut_shutdown.lock`，致使「膠片模擬 LUT」遭鎖死無法開啟（須拔電池冷重開）。在此向所有受影響用戶致上誠摯歉意，請立即升級至本版！
- **修復 WBI 休眠熱喚醒 LUT 鎖死（`film_sim_tab7.c`）**：使用者主動開啟「膠片模擬 LUT」時自動清除 `powering_off`、`unlink(LUT_SHUTDOWN_PATH)`、重置 `restore_registered = 0` 並重啟 ISP 保活執行緒，徹底根治關機再開機無法開啟 LUT 問題，同時 100% 保留關機原廠色彩還原。
- **新增「右滑喚出 LUT」極致輕量觸控手勢（`lut_swipe.c` → `LutSwipe_2019/2021.mod`，僅 `2,320 B`）**：僅掛鉤 `HOOK_PRS`/`HOOK_REL`（0 OSD 繪製、0 `reloc_words`，Tab 7 預設自動開啟），在拍攝介面從**螢幕右側向左滑**即可直接喚出 Sony 原廠透明 `ViewCreativeStyle` LUT 滾輪（MENU／回放介面自動避讓、零干擾原廠觸控對焦，實體長按快捷鍵維持可用）。
- **精簡移除「分頁圖示外觀」（`ModsTabLook`）**：減少 1 個 `libObj.so` 掛鉤，Tab 7 自動沿用原廠第 6 分頁圖示。
- **建置資訊**：`package_id = 0100e3b18c3d1bac`，`a6400-film-boot-v15.tar = 201,656 B`（`196.93 KiB < 256 KiB`），`bootstrap_sha256 = a025db1d54280609...`。

---

## [V5.5.0-SELDv1] - 2026-12-14（佳能級原生機身直出雙重曝光 ＋ 40% 半透明鬼影取景疊層 ＋ 同步 VSync 翻頁掛鉤 AF-C 零閃爍 ＋ EVF 支援｜⚠️ 2019 批次尚未實機測試）

- **全新「雙重曝光（`DoubleExp_2019/2021.mod` ＋ `dexp_worker.elf`）」Tab 7 第 11 模組**：
  - 零 `mpr_monio`／零 `mwf_monio`／零 `IFSYS` 掃卡，直接掛鉤 `libmpr.so :: MprIf::WriteStill` 於記憶體內完成 2 張合成並原地寫回，直出清晰 `1616×1080`（`Q=92`、Sony 原生 Baseline SOF0 + YUV 4:2:2 `H2V1` + 保留原廠 162B `APP1` 與 `thum_sz` 對齊），無需重插卡即可於機身 `▶` 順暢回放。
  - 內建佳能 5 種混合模式（`濾色 Screen` / `明亮 Lighten` / `平均 Average` / `加法 Add` / `黑暗 Darken`）與兩種拍完行為（`單次拍完停` 經 `DOFF` 握手自動切回 Tab 7「關閉」並卸載雙 Hook ／ `連續兩張組`）。
- **全新 Live View 40% 原生半透明鬼影取景疊層（`取景疊層：半透明40% | 關閉`）**：
  - 嚴守 `E0297/E0298` 硬體安全紅線（絕不外部開啟 `/dev/stream`），於 `im.elf` 內直讀已映射雙緩衝 `640×480` RGBA4444 OSD（`23a80000`/`23b16000`），輸出 `540×480`（`x=[50..590)` 1:1 幾何對齊）2×2 Bayer 抖動 `A=6`（40% 簽名透明度）鬼影，Sony HUD 零遮擋、進 `MENU` 自動暫隱、第 2 張快門落即清。
  - **同步 VSync 翻頁掛鉤（`libObj.so :: VdfIf::update_osd`，2019 `+0x70ab9a`／2021 `+0x70ab22`）**：在 GPU `PPF` 畫完後台緩衝、VPH `ch53` 翻頁前同步補繪鬼影並 `dsb` 排空寫緩衝，2021 實機驗證 **AF-C 60fps 連焦全程零閃爍、EVF 眼感切換正常**（僅初現瞬間因黑屏／自動檢視過渡輕閃 2 下）。
- **⚠️ 2019 早期出廠批次提示**：`DoubleExp_2019.mod` 雖已完成零售版 2019 `libmpr.so`／`libObj.so` 偏移與 12B 前導逐字節靜態核驗，但**尚未於 2019 實體機進行實測**；2019 機主請謹慎體驗或先使用穩定版 `V5.4.6-SKer`。

---

## [V5.4.6-SKer] - 2026-12-13（靜音快門解鎖 `SilentShutterUnlock` ＋ PR #35 關機原廠 ISP 還原加固）

- 新增 `SilentShutterUnlock_2019/2021.mod`（零 `mprotect`、零 `/dev/mem`，解鎖靜音快門下 PP / 相片效果 / HDR·DRO / 多框降噪 / Auto·SCN，保留閃光燈原廠安全灰顯）。
- 完整合入 `@miaodaxia80-droid` **PR #35**（關機原廠 ISP 還原加固 ＋ `SafeReset` 共用鎖 ＋ 本機校準快照）與三語 10-bit 4:2:2 錄影設定指南。

---

## [V5.4.5 Universal] - 2026-12-09（Issue #34 關機 Hook 保活與防抖競態鎖存熱修）

- 修復二級快門選單切換關閉時不卸載關機 Hook 保活與 `KEY_POWER_OFF` 防抖覆寫競態（Issue #34），並補齊 Win-NoWSL 包內 `tools/build_autoexec_hook.py`（Issue #36）。

---

## [V5.4.4 Universal] - 2026-12-08（SD `/SOUNDS/` 5 槽免轉碼 `.wav` 自訂快門音 ＋ 統一 Priority=2 零漏響 ＋ 單／連拍門控 ＋ FastBoot 極速開機）

- **新增 SD 卡 `/SOUNDS/` 5 槽免轉碼 `.wav` 自訂快門音（`freekb.c` + `shutter_sound.c` + `core_qemu.c`）**：
  - 支援直接將最多 5 個標準 `.wav` 檔（PCM 8/16/24-bit、Mono/Stereo、≤1 MB、≤1.2 秒）放入 SD 卡根目錄 `/SOUNDS/`，開機時由 `freekb.elf --scan-wav` 經裸設備（exFAT / FAT32+LFN / FAT16 / MBR / GPT）即場線性重採樣與 Clean-Room Sony 24 kHz 32-byte SDS ADPCM 編碼至 `/tmp_bt/mods/`。
  - Tab 7 →「快門聲音」升級為二級子選單（`音效來源：內建 | SD 卡 | 靜音關閉 | 原廠預設` ＋ `選擇音效`），選用 `SD 卡` 時自動顯示卡內實際 `.wav` 檔名。
  - **統一 5 槽同級 `Priority = 2`（`0x31 / 0x29 / 0x2A / 0x28 / 0x1D`）**：解決長音效（`Priority = 4` 自拍槽位）播放中切換至 `Priority = 2` 槽位遭 RTOS 音訊仲裁器靜默丟棄（05 槽無聲）的問題，同時 100% 保留原廠 2s/10s 自拍倒數提示音。
- **新增過片模式單／連拍精準門控**：直接讀取 `CmnViewModelWrpStlRecDriveMode::getDriveModeValue(int*)`，單拍僅觸發單次快門音、連拍維持 `InfraInput(0xa7)` 高頻連響。
- **FastBoot 極速開機**：以 `freekb.elf --filesize`（`0.05 ms` `stat()`）取代開機 `wc -c` 掃讀 53.2 MB 原廠 `.so` 檔，大幅縮短冷開機載入延遲。
- **合入 Issue #32/#33 `SafeReset` 強健性修復**與 **macOS 跨代理 AI 一鍵刷機 Skill**（致謝 `@wenxixixi-miao`）。

---

## [V5.4.3 Universal] - 2026-12-06（修復長按 C1/C2 快捷鍵雙事件打斷 ＋ 原廠音效靜默穿透保活）

- 合入 `@Merlin218` **PR #27**：以 `hk_group()` 歸組 Sony 雙事件並強化長按狀態機與 300ms 去抖，徹底修復長按 `C1` / `C2` LUT 快捷鍵失靈。
- 修復 `core_qemu.c` 在「快門聲音 = 原廠預設」時不再卸載 `ShutterSound.mod`，改為靜默穿透以保活 LUT 快捷鍵與 `KEY_POWER_OFF` 關機還原。

---

## [V5.4.2 Universal] - 2026-12-04（電影 10b 4:2:2 4K/1080p 自動連動防綠屏 ＋ 拔卡回原廠與 SD `A6400_OFF` 急停 ＋ 一鍵安全復位還原）

- **新增 `電影 10b 4:2:2`（`Cine422.mod`，2019/2021 雙版 `ORIL` 自動辨識，冷開機預設關閉）**：
  - 支援 **`6K超採1080 10b`（預設）** 與 **`4K高碼率 4:2:0`**，可自訂 4K 碼率（100M / 140M / 180M / 240M）、短 GOP 無 B 幀、DCV 柔和 50% 銳化與關閉錄影降噪（Movie NR）。
  - **V5.4.2 14 位元組硬體條件連動補丁**：於 `sfmc_enc_codec_video` 依 `[r4,#0x18]` (`compress`) 自動判定——原廠選單拍 1080p（`XAVC S HD 50M`）自動啟用 6K 超採 1080p 10-bit 4:2:2（~100 Mbps），切回原廠 4K（`XAVC S 4K`）自動保持 `chroma=0` 零綠屏高碼率 4K，免手動切換 Tab 7。
- **新增方案 A「拔卡回原廠 ＋ SD `A6400_OFF` 急停開關」（`freekb.elf --sd-guard`）**：
  - 唯讀裸設備掃描 exFAT / FAT32+LFN / FAT16 / MBR / GPT（已通過真機 exFAT 實測）：不插 SD 卡或根目錄放空檔 `A6400_OFF` / `A6400_OFF.txt` 即跳過 Tab 7 注入，100% 原廠開機。
- **新增 `安全復位還原`（`SafeReset.mod`）**：
  - 於 Tab 7 選擇 `安全復位還原 → 確認還原`，一鍵關閉 `Cine422` 並卸載 DCV、還原 `DisplayCal` VPH 螢幕校色與 `FilmSimLUT` 原廠 ISP 色彩並清除全部模組設定檔。

---

## [V5.3.0 Universal] - 2026-12-03（UI 60fps 加速 ＋ VPH 機背螢幕 5 檔校色 ＋ 連拍三聲快門引擎 ＋ 自選 LUT 快捷鍵與 18 格 SD LUT ＋ 純淨回歸原廠觸控）

- **新增 `UI 60fps 加速`（`PerfFix_2019/2021.mod`，開機自動記憶）**：
  - 7 處精確匹配 2019 / 2021 雙出廠版 `libObj.so` 之 Hook：解除 `WidgetSystem` 30fps 鎖定、降低按鍵連發遲滯、壓縮選單過場動畫至 2~4 影格並加速 `GEN_GridList` 捲動插值（`0.65f`），支援 `/tmp/a6400-perf.cfg` 跨重開機記憶與 `"SOFF"` 還原。
- **新增 `螢幕校色`（`DisplayCal.mod`，純 RAM 調控 VPH 機背螢幕 3×3 CCM，0 Hook）**：
  - 直接寫入 CXD90045 VPH 機背螢幕輸出通道（`0xF3445300..0xF3445314`），提供 `Apple P3 去綠` / `D65 標準中性` / `暖調電影屏` / `戶外鮮豔` / `原廠預設` 5 檔一鍵切換，含 150 ms 保活、`/tmp_bt/mods/vph_stock.bin` 原廠備份及 `/tmp/a6400-lcdcal.cfg` 持久化；**100% 僅影響機背螢幕預覽，絕不影響拍照 JPG / RAW / 錄影成片**。
- **移植 V4.3 `InfraInput(0xa7)` 連拍引擎至 `快門聲音`（`ShutterSound_2019/2021.mod`）**：
  - 結合 `KEY_SHUTTER_FULL`（`0x15010032`）`0 ms` 快速單點觸發與背景輪詢 `InfraInput::GetPhyKeyStatusCache(keys, 0xa7, 0)`（`180 ms` 首段延遲 → `95 ms` 高頻連發），徹底修復 V5.x 長按連拍只響第一下的問題；修正 `ss_now_ms()` 跨整秒時間跳變，並支援 5 檔 LUT 快捷鍵召喚。
- **自選 LUT 快捷鍵 ＋ SD 卡自訂 LUT 擴充至 18 格（`SD_LUT_Pack.mod` + `FilmSimLUT.mod`）**：
  - 「載入 SD LUT 包」新增 **LUT 快捷鍵**（`長按 MENU` / `長按 C1` / `長按 C2(刪)` / `長按 AEL` / `關閉`）與 **純SD卡 18格** 模式；外部 `.bin` 槽位上限由 6 格擴充至 18 格（註：改用 `C1`/`C2`/`AEL` 前，須先在相機原廠「自訂鍵 (拍攝)」將該鍵清空為「未設定」以免與系統原功能衝突）。
- **精簡移除第三方選單觸控外掛（純淨 8 模組 Tab 7）**：
  - 依社群回饋移除 `MenuTouchFull`，完全保留 Sony 原廠觸控對焦／觸控追蹤／回放雙擊縮放體驗，零誤觸干擾。

---

## [V5.2.7 Universal] - 2026-12-03（最後支持選單觸控版本 · 長按 MENU 一鍵召喚透明 LUT ＋ 全管線 5 點 ISP 保活 ＋ 半按快門自動鎖定）

- **新增「長按 `MENU`（>= 0.55 秒鬆開）一鍵召喚原生透明 LUT 浮層」（實機驗證通過，0% CPU、零閃屏、2019/2021 雙版通用）**：
  - `core_qemu.c` 新增 `core_summon_lut()` 並導出至 `/tmp_bt/mods/lut_summon.ptr`（`magic='LSUM'`），冷開機免進 Tab 7 即可直接呼叫 `FilmSimLUT.mod` 開啟原生透明 `ViewCreativeStyle`（`@V01D`）。
  - `ShutterSound_2019/2021.mod` 之 `ss_event_hook` 於 `EventManager::push` 量測 `KEY_MENU_PRESS (0x15010102)` 至 `KEY_MENU_RELEASE (0x15010101)` 按壓時長（`0.55–5.0s`，使用 `clock_gettime(CLOCK_MONOTONIC)` 零除法實作）；短按維持 100% 原廠 `MENU` 零延遲，長按鬆開立即彈出透明 LUT 預覽浮層。
- **徹底修復實機回報「多次切換 LUT 後成片偶發沒套上 LUT」之雙重根因（`FilmSimLUT.mod`）**：
  1. **全管線 5 點 ISP 保活**：`isp_worker_thread` 升級為每 60 ms 同步核對 `FC[32]`、`EC[32]`、`A0[0]`、`CC_TUNING` 與 `RefAdr0` 非零錨點，任一飄移立即原子重寫整條硬體管線（`EC + FC + A0 + A1 + B2 + RefAdr0 + CC_TUNING`），徹底杜絕 Sony RTOS 重載後僅補寫曲線卻遺失 3D LUT 與色彩矩陣導致成片脫色。
  2. **半按快門自動鎖定 LUT**：修正 `live_cs_exit()` 改為僅在明確按下 `MENU`（`action_id == 13`）時取消還原；選完 LUT 後直接半按快門開拍將自動鎖定並持久化目前濾鏡，不再誤觸 `cancel_restore`。
- **完整承襲 V5.2.6 Hotfix**：`螢幕 60fps`（`RearLcd60fps.mod`）與 `5GHz Wi-Fi`（`Wifi5GHz.mod`）已徹底解耦，四種開關組合全數獨立穩定。

---

## [V5.2.6 Universal] - 2026-12-02（純 RAM 5GHz Wi-Fi ＋ 螢幕 60fps 高畫質並存 ＋ 關機瞬間還原原廠防 CamShadow）

- **新增 `Wifi5GHz.mod`（Tab 7「`5GHz Wi-Fi`」，`1,436 B`，100% 純 RAM、零 `/usr` 與零 `Backup.bin` 寫入）**：
  - 動態定位 `/usr/lib/libNetService.so` 並嚴格 Fail-Closed 校驗頁 `+0x5f000` 內 6 處 Thumb-1 `movs r0/r1, #1` 後，以 `mprotect` + ARM `cacheflush` 翻轉為 `0x02`（5GHz），並共用 `Backup_read` Hook 覆寫 `0x00A50006=0x02`、`0x013E0022={0x02,0x95}`（Ch 149）與 `0x013E003A..4B=0x01`，自動記憶於 `/tmp/a6400-wifi5g.cfg`。
- **新增 `RearLcd60fps.mod`（Tab 7 三語「`螢幕 60fps` / `屏幕 60fps` / `Rear LCD 60fps`」，`1,348 B`，純 RAM 零寫入 `Backup.bin`）**：
  - Hook `libbackup.so + 0x1204`（修正 `rc < 0` 回傳值判據以相容實機 `Backup_read` 回傳位元組數 `1/2`），讓「顯示畫質 = 高」與機背螢幕 59.94/60fps 絲滑取景並存，開關即時生效並記憶於 `/tmp/a6400-lcd60.cfg`。
- **新增 `KEY_POWER_OFF (0x15010012)` 關機瞬間同步還原原廠 ISP（雙重防 `CamShadow` 汙染）**：
  - `ShutterSound_2019/2021.mod` 在 `EventManager::push` 轉發前攔截 `0x15010012`，透過 `/tmp_bt/mods/lut_poff.ptr` 同步呼叫 `FilmSimLUT.mod` 之 `live_poweroff_restore()`，於 Sony 寫入 `CamShadow` 前寫回純正原廠 `EC/FC/A0/A1/B2`、`CC_TUNING = 0xffff`、`RefAdr0 = 0`。

---

## [V5.2.4 Universal] - 2026-12-02（根治 CamShadow 濾鏡殘留 ＋ 15 KB 原廠色彩一鍵還原包）

- **根治「套用 LUT 關機再開機、點選原廠關閉仍殘留濾鏡」問題（`FilmSimLUT.mod`, `package_id = 9b71a07698774b88`）**：
  - 針對實機日誌查明根因：Sony 正常關機會將 DRAM 中的 `COLOR_A0 / A1 / B2` 與 `CC_TUNING` 寫入 `CamShadow` 備份；舊版 `snapshot_stock_matrices()` 誤將次日開機載回之濾鏡矩陣（如 Classic Chrome `0x040e`）保存為原廠快照，導致選回「原廠關閉」又將濾鏡寫回。
  - 新增 `is_clean_factory_a0()`（檢查 `cc_tuning == 0xffff` ＋ `A0` 出廠對角線區間 `1150..1330 / 1030..1210`）與一次性純淨原廠快照 `/tmp/a6400-stock-mat.bin`（64 B + FNV-1a）；遇汙染強制回退純正內建 `COLOR_A0/A1/B2_STOCK`。
- **更新 15 KB 獨立「原廠色彩一鍵還原補丁包」（`package_id = 6174474950d405d4`，免 WSL / WSL2 通用）**：
  - 修正 `cc_tuning_pa` 寫入正確 2-byte `0xffff`（Sony 原廠 3D LUT 關閉），歸零 1,215 B `RefAdr0`、寫回原廠 `EC/FC/A0/A1/B2` 並自動刪除所有 Mod 殘留；還原後正常撥開關關機一次即可覆寫 `CamShadow`。
- **GitHub 文件三語全面翻新**：新增 `README.zh-CN.md`（简体中文）與 `README.en.md`（English），更換 V5.2.4 實機雙封面圖與動態徽章排版。

---

## [V5.2.3 Universal] - 2026-11-30（二／三／四級選單全觸控 ＋ LUT 防抖防閃 ＋ `freekb.elf` 空間護盾）

- **二／三／四級系統 MENU 原生全觸控（`MenuTouchFull_2019/2021.mod`, MTF2 v3）**：完整支援三級子選單（`PAS_MenuListCategorizedItem` / `Modern` / `GroupedItem`）與內嵌四級彈窗（`PAS_MenuListPopup`），提供單擊高亮、再點進入／開彈窗、翻頁點、左右滑頁、單頁右滑返回與右下角 `MENU ↩` 返回。
- **原生透明 `ViewCreativeStyle` 硬體 ISP LUT 體驗升級（`FilmSimLUT.mod`）**：移除捲動中重複重排、修正 `#5 Tri-X 400` 切換閃爍、升級滑動防抖（35 ms）並維持背景 `isp_worker_thread` 96 點 `EC/FC` 實拍保活。
- **系統安全與空間護盾**：新增 4 KB 靜態 ARM `freekb.elf`（直接呼叫 `statvfs("/tmp")`）取代 BusyBox 缺失的 `df`/`awk`，並自動清理舊版殘留 `.pre-v3c-backup` / `.pre-compat-backup`。

---

## [V5.0 – V5.2.2 Universal] - 2026-11-26 ~ 2026-11-29（原生 Tab 7 模組系統 ＋ 即時硬體 ISP LUT ＋ 2019/2021 雙版通用）

- **全新原生 Tab 7「模組」架構（`mlv2` / `SMOD v2`）**：不佔用獨立浮層、100% 純 RAM 運行，自動判別 ILCE-6400 FW 2.00 **2019 前期版** 與 **2021 後期版**（`libObj.so` 偏移自動匹配 + 576B `.rodata` EC/FC 指紋 Fail-Closed 校驗）。
- **零延遲即時硬體 ISP 膠片 LUT**：內置 10 款精調膠片模擬 ＋ SD 卡免掛載唯讀直讀自訂 `.cube` LUT 包（`cube2a6400.py` 支援 Rec.709 與主矩陣色偏解放），搭配 `0x33/0x34/0x35` 三聲快門與 `boot.guard` 雙次防崩自動熔斷。

---

## [V4.3 SLEM (hany)] - 2026-11-25（雙版本 With Touch / With no Touch ＋ 永久相冊秒開快取 ＋ Sound Lite）

- **雙版本編譯開關（`With Touch` / `With no Touch` 穩定番）**：[`tools/build_v3_clite.sh`](tools/build_v3_clite.sh) 與 [`host-tests/build_ui_trial3.sh`](host-tests/build_ui_trial3.sh) 新增 `A6400_MTF2_ENABLE=0` 開關，提供保留自製選單觸控但不介入 Sony 原生系統 MENU 觸控之穩定番。
- **雙重曝光穩定性與一鍵取消重拍升級**：
  - 雙重曝光改為固定使用 `1.7MP` 內嵌預覽（`1616×1080`，雙圖合計約 `10 MiB` RAM），徹底解決 `6MP/12MP` 畫質下同時解碼兩張大圖觸發「影像解碼失敗」的問題。
  - 拍完第 1 張進入 `1/2待拍` 時，主選單右上角「套色相冊」自動變為醒目橘底 **「取消雙曝 1/2」**，點擊一鍵捨棄第 1 張並保持雙重曝光模式開啟（可直接重拍第 1 張，不需進細節設定關閉再開）。
- **防剛呼出假死雙重保護（`tid` 自癒 ＋ `ticker_layer` 重啟）**：[`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 於 `animate()` 改為在 `cur_tid != ui.tid` 時自動認領新執行緒 `tid` 不中斷迴圈，並於 `visibility(1)` 剛開啟選單時重新確保 `ui.ticker_layer` 維持啟用與 `set_animate(ui.ticker, 1)`，降低系統切換圖層導致選單停留畫面卻無響應的機率。
- **開機包 `gzip` 壓縮瘦身 52.6%**：[`host-tests/build_film_native_boot_package.py`](host-tests/build_film_native_boot_package.py) 改以 `gzip`（level 9、`mtime=0`）壓縮 `/tmp/a6400-film-boot-v15.tar`（`245,760 B` → `116,517 B`，省下 `129,243 B`），[`host-tests/film-runtime-v2-templates/bootstrap-local.sh`](host-tests/film-runtime-v2-templates/bootstrap-local.sh) 與 [`tools/pmca_deploy_v3_clite.py`](tools/pmca_deploy_v3_clite.py) 改以 BusyBox `tar -xzf` 解壓並保留 `tar -xf` 備援。
- **開機右上角「已就緒」微提示 ＋ 版號升級 `V4.3 SLEM`**：[`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 於開機首次掛載進入 UI 時在右上角閃出 1.2 秒綠色提示 `V4.3 SLEM 已就緒`（不影響 `a6400_ui_toast_v1.seq`）。
- **MPR 掃描抗雜訊與慢速大卡 `scan_timeout` 修復**：[`camera/native_capture_probe.c`](camera/native_capture_probe.c) 新增 `timing_trace_line()` 過濾穿插於 `MPR FileIf FFirst` 回應中的 `line=..., time=..., diff=...` 除錯追蹤行；[`host-tests/build_film_capture_daemon.sh`](host-tests/build_film_capture_daemon.sh) 將常駐模式單次目錄總掃描上限 `SCAN_MS` 與開機基準等待由 `45s/60s` 放寬至 `180s`（單筆指令卡死仍維持 `4s` 保護），並於 [`camera/film_capture_daemon.c`](camera/film_capture_daemon.c) `inventory_test_album()` 重設 `t->scan_started`，解決慢速卡／多照片資料夾開機誤觸 `scan_timeout` 退出問題。
- **套色相冊改讀 TEST 目錄 ＋ 16 槽位 RAM 秒開快取、預抓加速與掛載自癒（PR #15 + 效能與穩定性升級）**：
  - 套色相冊張數改為 SD 卡 `/A6400/TEST/F` + 7 位數字 + `.JPG` 的檔名索引，最多 1024 筆；超過時首頁顯示 `1024張+`。取電池後重新列出，不再只留本次開機的 16 張記憶體預覽。
  - **16 張 LRU RAM 秒開快取（`/tmp_bt/a6400-pv/c_*.bin`）＋ 智慧背景預抓**：剛拍完轉檔（含雙重曝光）直接寫入 10 MiB tmpfs 快取，開機掃描後自動預熱最新 1 張，瀏覽時自動預抓前後相鄰 4 張，並不重啟 `mpr_monio`／不重複掃描 `TEST` 與 `DCIM`；12MP 大圖預覽改走 `1/8` DC 極速解碼（`~25 ms`），實現 **0 秒秒開與零延遲連翻**。
  - 未命中快取之舊圖使用 `/tmp_bt/a6400-film-job` 臨時掛載 32 MiB 私有 tmpfs 解碼、完成或退出即卸載清除，並檢查 JPEG EOI（連續失敗 3 次顯示「讀取失敗」）；取消／切換讀回時以行程群組 `kill(-pid)` 終止子行程、重試 `umount2(..., MNT_DETACH)` 延遲卸載，並於每次轉檔任務前自動清理殘留掛載點。
  - 修正 16:9 液晶 `640×480` 比例，改以 `448×400` 顯示 3:2 照片（左右留黑邊）並依 EXIF 方向自動轉正直拍；修正重進相冊 `album_view_seq` 單調遞增防序號碰撞。
  - 保留 `dexp_mode`、`dexp_seq`、`dexp_pending` 欄位偏移與雙重曝光狀態，互不衝突。
- **Windows WSL2 跨版升級同步修復**：修復 [`tools/wsl_deploy.cmd`](tools/wsl_deploy.cmd) 與 [`tools/wsl_deploy.ps1`](tools/wsl_deploy.ps1) 中 `sync_deployer_scripts` 延遲展開損毀問題，確保舊版 V4.1/V4.2 使用者升級 V4.3 時一律自動更新至支援 `tar -xzf` 的最新部署腳本。
- **新增 V4.3 Sound Lite 純淨快門音分支版（原始碼建置）**：
  - 新增 [`tools/build_sound_lite.sh`](tools/build_sound_lite.sh)（共用 V4.3 驗證過之開機鏈，透過 `A6400_SOUND_LITE=1` 切換）與 [`camera/sound_lite_ui.h`](camera/sound_lite_ui.h)，提供奶油白＋霧黑極簡 Sound Deck UI（輕量元件池 60fps 無延遲、16 槽位、真實 24 kHz Sony SDS ADPCM 波形解碼視覺化、100% 全觸控翻頁／試聽／Hi+ 連拍開關／關閉）。
  - [`camera/film_capture_daemon.c`](camera/film_capture_daemon.c)、[`camera/native_capture_probe.c`](camera/native_capture_probe.c) 與 [`camera/film_native_command.c`](camera/film_native_command.c) 支援透過 Sony MPR + IFSYS 掃描並載入 SD 卡 `/A6400/SOUNDS/*.pcm` 至 RAM `/tmp_bt/a6400-sounds`，每組自訂音效各自綁定獨立 Sony APP BeepID（免重啟立即生效）。
  - 新增 [`tools/convert_sound_to_pcm.ps1`](tools/convert_sound_to_pcm.ps1) 與強化 [`tools/encode_sony_sds_adpcm.py`](tools/encode_sony_sds_adpcm.py)，Windows 拖曳 WAV/MP3 即可轉換為相機原生 24 kHz Sony SDS ADPCM `.pcm`。
- **CI 單元測試與文件同步**：修正 [`test_film_album_index.py`](test_film_album_index.py) 適配 `__attribute__((unused))` 函式宣告，並更新 [`README.md`](README.md) 與 [`docs/WINDOWS-WSL2-FAQ.md`](docs/WINDOWS-WSL2-FAQ.md) 至 V4.3 SLEM。

## [V4.2.1 DEXP (hany)] - 2026-11-23（雙重曝光 ＋ MTF2 自動重測）

- **新增「雙重曝光」（濾色 Screen / 變亮 Lighten / 平均 Average）**：[`camera/author_fast_jpeg.h`](camera/author_fast_jpeg.h)、[`camera/film_jpeg.cpp`](camera/film_jpeg.cpp)、[`camera/film_capture_daemon.c`](camera/film_capture_daemon.c) 實作純整數快速混合（12MP 自動上限 6MP 防 OOM），拍第 1 張跳出 `1/2 已拍` Toast，拍第 2 張自動混合並觸發即時預覽小窗與套色相冊。
- **嚴格 LUT 互斥保護**：開啟雙重曝光自動關閉 LUT；雙曝 `1/2` 未拍完時鎖定禁止開啟 LUT（切回「關閉」即可隨時取消）。
- **MTF2 原生 MENU 觸控自動重測**：[`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 於進入「細節設定」或點擊「原生MENU觸控」列時自動重測，解決 A6400 `v2.00` 開機慢載入 `CautionConfig.so` 誤判「不支援」問題；`--diag` 新增 `IM_MAPS` 診斷。

## [V4.1 SLEM (hany)] - 2026-11-23（Sony LUT Extra Menu）

> 實機驗收基準：Sony ILCE-6400（FW `Ver. 2.00`）繁體版 `package=dfa7580185a22524`／公開純淨版 `82e0803acccb631b`（簡體版 `12e10d4d18d68e6e`／`dc2e836c204d4180`）

### 新增功能（Added）
- **哈蘇瑞士工業風 2×2 田字格主選單（無自動隱藏）**：
  - [`camera/film_menu.c`](camera/film_menu.c)、[`camera/film_native_view.c`](camera/film_native_view.c)、[`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 全新設計 2×2 清晰佈局（左上 `LUT 設定`、右上 `套色相冊`、左下 `快門聲`／`細節設定`、右下 `畫質`）與單頁雙欄 10 款膠片風格清單，取消 20 秒自動隱藏，讓調整參數不再中斷。
- **100% 保留原廠回看相簿（`▶`）＋ 原生零閃屏真彩色預覽（`RGBA4444`）**：
  - 徹底不挾持 Sony 原廠播放鍵；已套色照片改由自製選單右上角「套色相冊」專屬瀏覽（`608×400`），拍完轉檔完成後於右下角自動彈出 `240×160` 即時預覽小窗。
  - [`camera/film_preview_osd.c`](camera/film_preview_osd.c) 與 [`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 改採 `GEN_CacheInsImg`＋`CreateImageParam(fmt=7)` 原生硬體圖層直接繪製，完全零閃屏、零色偏。
- **三段畫質新增 `12MP 超清`（`4240×2826`）**：
  - [`camera/author_fast_jpeg.h`](camera/author_fast_jpeg.h) 與 [`camera/film_jpeg.cpp`](camera/film_jpeg.cpp) 新增 `12MP 超清` 檔位（可於 `1.7MP 極速` / `6MP 高清` / `12MP 超清` 之間一鍵切換）。
- **整合原生 MENU 全觸控（MTF2）**：
  - [`camera/mtf2_native_touch.h`](camera/mtf2_native_touch.h) 在既有 Appframework UI 執行緒直接驅動 Sony 原生 `MENU` 全頁觸控、滑動翻頁與彈窗點選，並可於選單內獨立開關（改採模組相對 RVA＋10 組機器碼指紋驗證＋精確 `/CautionConfig.so` 比對，不相容機型自動安全靜默停用）。
- **零冷卻＋長按 Hi+ 高速連拍快門音（`A-A-A-A-A-B-C`）**：
  - 取消快門音效觸發冷卻限制並加入長按連拍重複節拍（`hold=180ms`、`repeat=95ms`），單拍與高速連拍跟手不卡音（公開版預設不含私人 `.pcm` 音檔）。

### 跨韌體相容性強化（Compatibility — Sony A6400 / A6100）
- **動態掃描與只讀 `/usr` ARM32 ELF 校驗**：
  - [`camera/film_native_command.c`](camera/film_native_command.c) 與 [`camera/native_capture_probe.c`](camera/native_capture_probe.c) 保留原定雜湊快速通道，並加入原始 `SYS_fstat64`/`SYS_stat64`＋`/proc/mounts` 唯讀 `/usr` ARM32 ELF 驗證（無額外 GLIBC 符號相依），跨 A6400 / A6100 韌體免重編。
  - [`camera/native_ui_load_guard.c`](camera/native_ui_load_guard.c) 導入三層觸控掛載搜尋（A6400/A6100 快速偏移 → `WidgetSystem::postMouseRelease` 符號鄰域掃描 → 全 `libObj.so` RX 唯一簽章掃描）。
  - [`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 加入 `BMP_*` vtable thunk 與 `GEN_CacheInsImg::clearImage` 動態掃描及 `GEN_Label` 字型防禦回退。
  - [`tools/build_autoexec_hook.py`](tools/build_autoexec_hook.py) 與 [`tools/pmca_deploy_v3_clite.py`](tools/pmca_deploy_v3_clite.py) 改為動態 `.text` 區段修補並支援備援宿主函式庫（`libcompassutil.so` / `libInfraNfc.so`）。
  - [`host-tests/film-runtime-v2-templates/runtime-start.sh`](host-tests/film-runtime-v2-templates/runtime-start.sh) 調降執行緒穩定門檻（`174 → 120`）以兼容 A6100 並要求連續 3 秒穩定。

### 問題修復（Fixed）
- **修復回滾原廠後仍殘留舊版選單**：[`tools/pmca_deploy_v3_clite.py`](tools/pmca_deploy_v3_clite.py) 改為徹底清除 `/etc/ld.so.preload` 內的 `a6400-autoexec` 條目與所有 `.pre-v3c-backup` 檔案並做回滾驗證（不再還原升級前的舊版備份）。
- **修復 Windows WSL2 `PREP_UP_FILE failed rc=None` 與 `054C:0336` 重掛逾時**：[`tools/usbipd_watch.cmd`](tools/usbipd_watch.cmd) 與 [`tools/wsl_deploy.cmd`](tools/wsl_deploy.cmd) 停止對已 `Attached` 裝置重複執行 `usbipd bind --force`，新增 18 秒重掛輪詢、Linux `/sys/bus/usb` 可見性確認與既有 WSL 實例自動腳本同步。
- **修復 FAQ PowerShell 語法錯誤與明確規範「必開藍牙＋必開觸控」**：補上 PowerShell `& ` 呼叫運算子，並於安裝器黑視窗與 [`docs/WINDOWS-WSL2-FAQ.md`](docs/WINDOWS-WSL2-FAQ.md) 加入醒目紅色警告提醒開啟相機 `藍牙功能 = 開`（`飛航模式 = 關`，無需配對手機）與 `觸控操作 = 開`。

---

## [V3.9 SSLF] - 2026-11-20（Sony Super LUT FILM）

> 實機驗收基準：`package=7ec416fa937fab67`（`194,560 B <= 196,608 B`）

### 新增功能（Added）
- **免依賴藍牙開機自動掛載 `/tmp_bt` ＋ `/etc/a6400-autoexec.so`**：
  - [`tools/build_autoexec_hook.py`](tools/build_autoexec_hook.py) 與 [`host-tests/film-runtime-v2-templates/bootstrap-local.sh`](host-tests/film-runtime-v2-templates/bootstrap-local.sh) 在 `/tmp_bt` 仍為唯讀根目錄時自動掛載 `size=2048k tmpfs`，建立鎖失敗時於 `/tmp/a6400-hook-err.log` 寫入單行診斷（無須再強迫維持 `Bluetooth 功能 = 開`）。
- **多組自訂快門音切換與 SD 卡安全覆寫**：
  - [`camera/charo_bind.c`](camera/charo_bind.c) 擴充支援三組 `MS_BIND` 可選槽位（`0x33 Dslr_Emnt_WPS_Connect.bin`、`0x34 Dslr_Emnt_WPS_PBC.bin`、`0x35 Dslr_Emnt_WPS_Push.bin`）與 `--apply` 命令。
  - [`camera/native_film_ui_trial3.c`](camera/native_film_ui_trial3.c) 與 [`host-tests/build_ui_trial3.sh`](host-tests/build_ui_trial3.sh) 支援單槽與多槽（`A6400_CHARO_MULTI=1`）循環切換：`日文 Charo` → `Bling Bling`（或 `SD自訂`）→ `iPhone 快門` → `關閉`。
  - [`camera/film_native_command.c`](camera/film_native_command.c) 新增只讀 `IFSYS sound` 命令讀取 SD 卡 `A:/A6400/CHARO.PCM`／`SHUTTER.PCM`（`1–29,760 B`）原地覆寫 `tmpfs`；**明確規範音效必須編碼為 Sony 24 kHz SDS 32-byte ADPCM**（含對應驗證結果：43–50 dB SNR、`bad_hdr=0`）。
- **選單即時狀態顯示（`a6400_ui_status_v1`）**：
  - 在維持 `sizeof(ui) == 1120` 快照 ABI 不變前提下，新增獨立導出結構 `a6400_ui_status_v1`（magic `0x53544156`），於主標題列即時顯示轉檔中／已轉張數與 `/1024` 佇列容量，並於「膠片細節」分頁底部顯示 `佇列:M/1024 | 畫質`。
- **防截斷安全部署器、`--safe-serial`（A6100 / Windows 強化）、`--rollback` 與 `--diag`**：
  - [`tools/pmca_deploy_v3_clite.py`](tools/pmca_deploy_v3_clite.py) 將所有 `serviceshell` 指令分塊控制在 `<= 180` 字元並支援 `extra_persistent_files` 與雙向 SHA-256 讀回校驗，新增 `--rollback`（還原 `.pre-v3c-backup` 或清除掛勾）與 `--diag`（蒐集 10 項機身狀態與日誌）。
  - 納入 Windows / Sony A6100 實測強化：Windows 自動啟用 `--safe-serial`（`100 B / 20 ms` 分片寫入、`fast=False` 收尾 `0.15s` 上限防雜訊卡滿 timeout）、`echo` + `wc -l` 冪等防重複寫入與 `__B64_L__` 行數預檢。

### 效能最佳化（Performance）
- **無 NEON 環境下之位元等價 6MP 解碼倍速優化**：
  - [`vendor/picojpeg.c`](vendor/picojpeg.c) 實作 32-bit MSB 位元緩衝、暫存器快取 AC 解碼與 DC-only EOB 快速通道；[`camera/rt.c`](camera/rt.c) 改為 32-bit 字組 `memset`。
  - 主機基準測試 `A6409675-original.JPG`（`6MP`）：`decode_ms` 由 `249 ms → 138 ms`（全流程 `304 ms → 194 ms`），輸出 JPEG 與 V3.5.1 **100% 位元一致**。
  - 實機冷開機實拍（`A6409868.JPG`，`portra_400`, `grain=2`, `halation=1`, `1.7MP`）：`read=1350ms`、`render=3140ms`（`decode_ms=1166`, `film_ms=496`, `encode_ms=1147`）、`commit=1240ms`，總耗時 **`total_ms=6690`**（`result=0`、`target_verified=1`）。

### 問題修復（Fixed）
- **修復 PMCA 切換服務模式逾時（`USBTimeoutError` / `054C:0CA8 → 054C:0336` 卡死）**：
  - [`camera/film_capture_daemon.c`](camera/film_capture_daemon.c) 在 `FILM_CAPTURE_PERSISTENT` 模式下於 `scan == -2`（`media_unavailable`，含 USB 大容量儲存卸載 SD 卡時）主動呼叫 `transport_stop(&transport)` 釋放 `/usr/bin/mpr_monio.elf` 並休眠 `2000u` ms；實機冷開機後直接插線跑 `--diag` **無須 `/disable_hook` 即一次順利切入 `054C:0336`**。
- **修復 `/etc` 與 `/tmp` 共用 `/dev/nflasha10` Inode 導致誤刪開機掛勾**：
  - A6400 上 `/etc` 與 `/tmp` 同為 `/dev/nflasha10` 目錄別名（同一 inode）；[`tools/pmca_deploy_v3_clite.py`](tools/pmca_deploy_v3_clite.py) 移除在安裝 `/etc/a6400-autoexec.so` 後誤刪 `/tmp/a6400-autoexec.so` 的邏輯並保護回滾路徑。
- **修復 `/tmp_bt` 預設 `1024k tmpfs` 上限空間不足**：
  - 部署暫存改掛載獨立 `size=2048k tmpfs` 於 `/tmp_bt/v3c_up`，部署完成前自動卸載清理。
- **修正守護行程掃描與錯誤恢復**：
  - [`host-tests/build_film_capture_daemon.sh`](host-tests/build_film_capture_daemon.sh) 調整穩定窗口 `CAPTURE_WAIT_MS=4000u`、`CAPTURE_BASELINE_INTERVAL_MS=750u`、`CAPTURE_STABLE_MS=800u`。
  - [`camera/native_capture_probe.c`](camera/native_capture_probe.c) 安全略過非錯誤類 `[AVIMMGR]`／`[MprCnv]` 背景雜訊；[`camera/film_capture_daemon.c`](camera/film_capture_daemon.c) 修正 `RAM_JOB_READ_RETRY` 後誤殘留 `uncertain=1` 導致守護行程提前停止的問題。
- **修正 Linux GCC / glibc 單元測試相容性**：
  - [`test_native_film_view.py`](test_native_film_view.py) 以 `model_syscall` 避開 ELF PLT 攔截並修正 `snprintf` 重疊緩衝未定義行為，確保在 macOS 與 Ubuntu Linux（GitHub Actions CI）皆能全數通過。
- **文件與排雷規範完整化**：
  - 擴充 [`docs/部署與操作規範.md`](docs/部署與操作規範.md) 第六節「完整實戰排雷手冊」，正式改推 **Windows 10/11 使用 WSL2 + `usbipd-win --auto-attach` 部署**（避開 Win11 原生 `libusb-win32`/Zadig 驅動問題），並補齊 `--pmca-dir`、`--install-hook`、`/disable_hook`/`/A6400/DISABLE`、24 kHz Sony SDS 格式要求、`/dev/nflasha10` 空間檢查與冷開機驗收步驟。

---

## [V3.5.1 Fast SP] - 2026-11-19

> 實機驗收基準：`package=5b079b295c2a7a27`；對應公開發布：`v3.5.1-fast-sp`

- **「膠片細節」子分頁（`FILM_MENU_DETAILS`）**：主選單新增第 3 列，可於拍攝期動態切換 **顆粒強度 `0–3`**（`無 (加速)`／`輕微`／`標準`／`濃厚`）與 **底片光暈 `開 / 關`**（關光暈時略過 `film_mask_blur`，`mask_kib=0`）及一鍵恢復預設。
- **編譯與演算法提速**：[`vendor/jpge.cpp`](vendor/jpge.cpp) 啟用 `-O3`、精簡 `DCT_MUL`、移除子閾值 64-bit 乘法、`inline put_bits`／`noinline flush_output_buffer`；[`camera/author_film.c`](camera/author_film.c) 預縮放 `bell_scaled[256]` 並將水平模糊改為 `O(1)` 滑動視窗；[`camera/film_ram_job.sh`](camera/film_ram_job.sh) 以 `busybox ls -ln` 單次 `lstat` 取代 `wc -c`。
- **公開建置與架構澄清**：將 `1.7MP / 6MP` 畫質切換自私人音效宏解耦、確認實機 `/proc/cpuinfo`（ARMv7 Cortex-A5 **無 NEON**）、補足 exFAT／FAT32 原生相容性、`1,024` 張佇列上限與連拍寫尾 `stage=source_size` 安全保護實證。
- **實機實拍耗時**：`1.7MP 極速` **`5,650 ~ 5,950 ms`**（`grain=0, halation=0`）；`6MP 高清` **`17,490 ms`**。

---

## [V3.5 Fast] - 2026-11-18

> 實機基準：`package=ff85fe8a9a317b68`

- 引入 `picojpeg` 8-bit Huffman 查表與 `6MP`（`3000×2000`）真半尺度 IDCT（跳過完整 8×8 逆變換）。
- 實機 `6MP` 由 `33.41 s` 大幅縮短至 `20,960 ms`，`1.7MP` 約 `8,160 ms`（預設 `grain=2, halation=1`）。

---

## [V3.4 Base LTR] - 2026-11-18

> 實機基準：`package=2bdd6b742789b8e7`

- 主選單左下角新增 **`畫質: 1.7MP 極速 / 6MP 高清`** 一鍵切換。
- 輸出檔名改為與原圖後 4 碼直觀對應之 `F<原圖4碼><3碼亂數>.JPG`。
- 新增完整機上渲染分段計時輸出 `RAM_JOB_TIMING`。

---

## [V3.2 Universal / Charo] - 2026-11-17

- 導入執行期動態抽取機身 `/usr/lib/libAK8975.so` 產出獨立掛勾（不帶走機身專有二進位）、動態掃描 `im.elf` PID（[`camera/im_pid_find.h`](camera/im_pid_find.h)），並支援選配私人快門音效掛載測試。

---

## [V3.1 CLite] - 2026-11-17 ~ 2026-11-18

> 歷史回滾基準：`package=77e49f2132ca0878`；對應公開發布：`v3.1-clite-toast-stable-20261118`

- 建立半透明深色浮層卡片與 Sony Alpha 橘條 UI 視覺定版、左下角 Toast 進度 HUD（`a6400_ui_toast_v1`）、`-O2` 編譯與精簡寫卡雜湊驗證，確立雙向 `<= 196,608 B` 純 RAM 開機包規範。

---

## [V0 / V1 / V2 Lite] - 2026-11-14 ~ 2026-11-16

- **V2 Lite**：確定純 RAM（`/tmp_bt`）掛載架構、原生 `mwf_monio` `IFSYS` 只讀原片＋非破壞寫入 `/A6400/TEST/`、以及獨立寫卡安全驗證與鎖定機制。
- **V0 / V1 Beta**：完成 `MENU + 放大鏡` 組合鍵召喚原型、`Appframework` UI 執行緒接駁與觸控回饋測試。

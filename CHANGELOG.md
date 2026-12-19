# Changelog · Sürüm Geçmişi

**Türkçe / English** · [Ana Sayfa (TR)](README.md) · [Home (EN)](README.en.md)

> **SemVer:** Sürümler 3 basamaklı (MAJOR.MINOR.PATCH), acil düzeltmelerde 4 basamaklı (MAJOR.MINOR.PATCH.HOTFIX) olarak ilerler.

---

## [v1.1.2] — 2026-12-19

### English
- **Haptics & Trigger Reliability (`src/controller_haptics.cpp`, `src/rumble.cpp`, `src/rumble.hpp`, `src/runtime_driving.cpp`, `src/runtime.cpp`):** `setControllerTriggerFeedback()` and `stopAllTriggerFeedback()` now report completion status so lock contention or transient SDL write failures never silently leave DualSense adaptive triggers or trigger rumble stuck on (retried on the next frame, including after focus loss). Added `shouldKeepRumbleLeaseAlive()` so low `RumbleStrength` values keep the 40 ms watchdog alive while trigger haptics remain active without oscillating Xbox WGI triggers.
- **DirectInput & Updater Hardening (`src/dinput_hook.cpp`, `src/updater.cpp`):** Triggered startup native controller discovery in `createHook` for non-Sony mapped gamepads before LFS finishes DirectInput setup, reset `splitPedals` when a new data format omits sliders with a buffer-size guard in `stateHook`, and moved WinHTTP request ownership strictly onto the worker thread with `2500/3500/3500/3500` ms timeouts, per-call cancel checks, and `FreeLibraryAndExitThread` DLL pinning.
- **UI, Keyboard, CI & Packaging (`src/hud.cpp`, `src/runtime_shortcuts.cpp`, `src/driving_shortcuts.hpp`, `src/keyboard.cpp`, `src/runtime.cpp`, `.github/workflows/ci.yml`, `tools/install-common.ps1`, `tools/package.ps1`):** Added `canCloseStickyQuickHubWithQuickButton()` to keep Quick Hub close logic and footer hints consistent with clipped rendering, added row/column bounds checks in the virtual keyboard, guarded `shutdownRuntime()` and `previousWndProc` cleanup during window destruction, propagated `$LASTEXITCODE` in CI steps, extended backup pruning to `repair-*` folders, included `VALIDATION.md` in binary ZIP packages, and refreshed docs/templates (`banner.svg`, `bug_report.yml`, `ARCHITECTURE.md`, `KONTROLLER.md`, `CHANGELOG.md`, `README.md`).

### Türkçe
- **Haptik ve Tetik Güvenilirliği (`src/controller_haptics.cpp`, `src/rumble.cpp`, `src/rumble.hpp`, `src/runtime_driving.cpp`, `src/runtime.cpp`):** `setControllerTriggerFeedback()` ve `stopAllTriggerFeedback()` artık başarı durumu döndürerek kilit çakışması veya geçici SDL yazma hatalarında DualSense adaptif tetiklerin ve tetik titreşiminin açık takılı kalmasını önlüyor (odak kaybı dahil sonraki karede yeniden deneniyor). `shouldKeepRumbleLeaseAlive()` ile düşük `RumbleStrength` değerlerinde tetik haptiği aktifken 40 ms watchdog korunarak Xbox WGI tetik salınımı engelleniyor.
- **DirectInput ve Güncelleyici Sertleştirmesi (`src/dinput_hook.cpp`, `src/updater.cpp`):** Sony dışı yerel gamepad'lerde açılışta DirectInput kurulumundan önce `createHook` içinden kontrolcü taraması başlatılıyor, kaydırıcı içermeyen yeni veri biçimlerinde `splitPedals` sıfırlanıp `stateHook` tampon boyutu doğrulanıyor ve WinHTTP istek sahipliği `2500/3500/3500/3500` ms zaman aşımı, çağrı öncesi iptal kontrolü ve `FreeLibraryAndExitThread` DLL kilitlemesiyle tek thread'e taşınıyor.
- **Arayüz, Klavye, CI ve Paketleme (`src/hud.cpp`, `src/runtime_shortcuts.cpp`, `src/driving_shortcuts.hpp`, `src/keyboard.cpp`, `src/runtime.cpp`, `.github/workflows/ci.yml`, `tools/install-common.ps1`, `tools/package.ps1`):** `canCloseStickyQuickHubWithQuickButton()` ile Hızlı Menü kapatma kuralı ve alt bilgi metinleri kırpma (`PushClipRect`) korumasıyla eşitlendi, sanal klavyeye satır/sütun sınır kontrolleri eklendi, pencere kapanışında `shutdownRuntime()` ve `previousWndProc` temizliği güvenli hâle getirildi, CI adımlarında `$LASTEXITCODE` kontrolü eklendi, yedek temizliği `repair-*` klasörlerini kapsayacak şekilde genişletildi, `VALIDATION.md` ikili ZIP paketine eklendi ve belgeler/şablonlar (`banner.svg`, `bug_report.yml`, `ARCHITECTURE.md`, `KONTROLLER.md`, `CHANGELOG.md`, `README.md`) güncellendi.

---

## [v1.1.1.1] — 2026-12-19

### English
- **DirectInput Non-Exclusive Acquisition Fallback (`src/controller_axes.hpp`, `src/dinput_hook.cpp`):** Hooked `IDirectInputDevice8::Acquire` and `SetCooperativeLevel` for supported gamepads. When an external background app (such as Steam) holds exclusive priority and `Acquire()` returns `E_ACCESSDENIED` / `DIERR_OTHERAPPHASPRIO`, LfsPad automatically switches the device to `DISCL_NONEXCLUSIVE` (preserving other cooperative flags and leaving unfocused `DISCL_FOREGROUND` windows untouched) and retries `Acquire()` so driving and `Axes / FF` inputs never stall.

### Türkçe
- **DirectInput Özel-Olmayan Erişim Geri Dönüş Koruması (`src/controller_axes.hpp`, `src/dinput_hook.cpp`):** Desteklenen gamepad'ler için `IDirectInputDevice8::Acquire` ve `SetCooperativeLevel` çağrıları hook'landı. Arka plandaki bir uygulama (ör. Steam) özel erişim önceliğini tuttuğunda ve `Acquire()` `E_ACCESSDENIED` / `DIERR_OTHERAPPHASPRIO` döndürdüğünde, LfsPad cihazı otomatik olarak `DISCL_NONEXCLUSIVE` moduna geçirip (diğer bayrakları koruyarak ve ön planda olmayan `DISCL_FOREGROUND` pencerelere dokunmadan) `Acquire()` çağrısını yeniden dener; böylece sürüş ve `Eksenler / FF` girişleri kilitlenmez.

---

## [v1.1.1] — 2026-12-18

### English
- **Right-Stick Camera Stability on Secondary Modifier (`src/controller_axes.hpp`, `src/dinput_hook.cpp`, `src/runtime.cpp`):** Holding the secondary modifier (`LB`) while driving now freezes the right stick at its pre-hold resting value instead of snapping to raw center, uses deadzone-scaled release for worn sticks, invalidates cached values on early-return paths, and ensures suppressed POV tap-replay never leaks through active filters.
- **Easier Gamepad Menu Navigation (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime_menu.cpp`, `src/runtime.cpp`):** Skips auxiliary slider `<`/`>` and matched scrollbar arrows automatically, prioritizes prominent menu buttons with active-card initial focus, adds `LT`/`RT` edge-triggered bottom-corner action jumps with toggle-back, and accelerates repeat scrolling across menus.
- **Reliability & Bug Fixes (`src/platform.cpp`, `src/runtime_shortcuts.cpp`, `src/runtime_settings.cpp`, `src/controller_haptics.cpp`, `src/controller_wgi.cpp`):** Fixed Quick Hub `LB`/`RB` tab switching when sharing `SecondaryModifier`, gated menu/settings trigger repeat behind neutral arming, hardened DXGI vtable hooks with `graphicsHookMutex` + `hookVtableSlot`, added case-insensitive `ig_` XInput DirectInput path detection, fixed stale mouse wake focus and Settings-over-keyboard input priority, gated DualSense/trigger/WGI haptic state updates on device capabilities and write success, and modularized runtime/controller/DirectInput internals under `src/`.

### Türkçe
- **İkincil Tuşta (`LB`) Sağ Analog Kamera Kararlılığı (`src/controller_axes.hpp`, `src/dinput_hook.cpp`, `src/runtime.cpp`):** Sürüşte `LB` basıldığında sağ analog sabit merkeze sıçramak yerine basış öncesi değerinde dondurulur, ölü bölge ölçekli serbest bırakma ile aşınmış kollarda takılı kalmaz ve bastırılan POV tekrarları dışarı sızmaz.
- **Daha Kolay Menü Gezinmesi (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime_menu.cpp`, `src/runtime.cpp`):** Kaydırıcı `<`/`>` okları ile eşleşmiş kaydırma çubuğu okları otomatik atlanır, büyük buton önceliği ve aktif kart başlangıç odağı uygulanır, `LT`/`RT` ile alt köşe aksiyon butonlarına tek basışla gidilip dönülebilir ve menü kaydırma hızlanır.
- **Kararlılık ve Hata Düzeltmeleri (`src/platform.cpp`, `src/runtime_shortcuts.cpp`, `src/runtime_settings.cpp`, `src/controller_haptics.cpp`, `src/controller_wgi.cpp`):** `SecondaryModifier` ile çakışan Hızlı Menü `LB`/`RB` sekme geçişi düzeltildi, duraklatma ve ayar ekranlarında tetiklerin nötrlenmeden tetiklenmesi engellendi, DXGI vtable kancaları `graphicsHookMutex` + `hookVtableSlot` ile güçlendirildi, küçük harfli `ig_` DirectInput yolu desteği eklendi, ayarlar açıkken gizli sanal klavyenin girişi yakalaması ve eski fare konumuyla odak atlaması giderildi, DualSense/WGI titreşim kontrolleri eklendi ve `src/` modülerleştirildi.

---

## [v1.1.0] — 2026-12-14

### English
- **Native LFS Options Integration (`src/native_options.cpp`, `src/settings_ui.cpp`):** LfsPad settings are now integrated directly into LFS's own **Options → Controls → Gamepad**, **Options → Display**, and **Options → Misc** tabs with instant live saving and automatic LFS language synchronization (Turkish / English).
- **Secondary & Long-Press DirectInput Layers — 28 Virtual Combos (`src/controller_axes.hpp`, `src/platform.cpp`, `src/runtime.cpp`):** Added a customizable secondary modifier layer (such as `LB + Right Stick Up/Down` ETS2-style shifting or `LB + any button`) and a configurable long-press layer (`16` secondary + `12` long-press virtual DirectInput buttons) assignable to any control in LFS's Controls screen.
- **Customizable Quick Action Trigger & 38 Driving Shortcuts (`src/driving_shortcuts.hpp`, `src/runtime.cpp`):** Added a customizable Quick Action button and expanded driving shortcuts from 22 to **38 LFS commands** — bringing LFS keyboard-only functions (`F9–F12`, HUD toggle, auto/manual gear switching, chat, and votes) to the controller.
- **LFS `0.8D` Support & Setup Diagnostics:** Full Live for Speed `0.8D` (`B6C35684…D9994A`) support, AoB scanner fallback, virtual keyboard, and Setup Diagnostics/Repair.

### Türkçe
- **Yerel LFS Seçenekler Entegrasyonu (`src/native_options.cpp`, `src/settings_ui.cpp`):** LfsPad ayarları artık doğrudan LFS'nin kendi **Seçenekler → Kontroller → Gamepad**, **Seçenekler → Görünüm** ve **Seçenekler → Diğer** sekmelerine entegre edildi; değişiklikler anında kaydedilir ve LFS diliyle (Türkçe / İngilizce) otomatik eşzamanlanır.
- **İkincil ve Uzun Basış DirectInput Katmanları — 28 Sanal Kombinasyon (`src/controller_axes.hpp`, `src/platform.cpp`, `src/runtime.cpp`):** LFS'nin Kontroller ekranında tüm kontrollere atanabilen özelleştirilebilir ikincil kombinasyon katmanı (ör. ETS2 tarzı `LB + Sağ Analog Yukarı/Aşağı` vites veya `LB + herhangi bir tuş`) ve uzun basış katmanı (`16` ikincil + `12` uzun basış sanal tuşu) eklendi.
- **Özelleştirilebilir Hızlı İşlem Tuşu ve 38 Sürüş Kısayolu (`src/driving_shortcuts.hpp`, `src/runtime.cpp`):** İsteğe göre atanabilen Hızlı İşlem tuşu eklendi ve sürüş kısayolları 22'den **38 LFS komutuna** çıkarıldı — LFS'nin klavyeye özel işlevleri (`F9–F12`, HUD gizleme/açma, oto/manuel vites geçişi, sohbet ve oylamalar) gamepad'e getirildi.
- **LFS `0.8D` Desteği ve Kurulum Tanılama:** Tam Live for Speed `0.8D` (`B6C35684…D9994A`) desteği, AoB imza tarayıcısı, sanal klavye ve Kurulum Tanılama/Onarım özellikleri dahildir.

---

## [v1.0.6] — 2026-12-14

### English
- **Streamlined Settings & Navigation (`src/settings_ui.cpp`, `src/runtime.cpp`, `src/core.hpp`):** Reorganized the native **Options → LfsPad** screen to 13 main rows + 4 right action buttons (*Button bindings*, *Driving shortcuts*, *Driving feel & haptics*, *Test vibration*) with `Save`/`Cancel`. Moved *Steering deadzone* and *Vibration preset* into *Driving feel & haptics*.
- **Focused Driving Shortcuts (`src/driving_shortcuts.hpp`):** Trimmed 50 driving commands down to the 22 essential commands across 3 categories (*Lights*, *View / HUD*, *Race & Pit*), reduced the Quick Hub (`Back + LB/RB`) to 4 tabs, and preserved existing INI slots while converting any removed tokens cleanly to `off`.
- **Single-Config INI & Legacy Migration (`src/config.cpp`, `src/driving_presets.hpp`):** Replaced the 3-slot player/car profile system with a single `[General]` + `[Input]` configuration and automatically migrated legacy `InputMonitor=2/3` settings to `TelemetryHud=1`.
- **Removed Niche/Unused Extras:** Removed custom *Menu shortcuts* (`Back + D-pad` / `SettingsModifier`), the *Controller Check* wizard and live input bars (keeping *Test vibration* and *Telemetry HUD*), *Gyro steering*, legacy `PlayStation3SonyDriver` (`sixaxis.sys`) INI handling, and Setup *Backup / Restore Config* buttons (`LfsPadSetup`).
- **LFS `0.8D` & Diagnostics:** Full Live for Speed `0.8D` support (`B6C35684…D9994A`), AoB scanner fallback, virtual keyboard, and Setup Diagnostics/Repair remain active.

### Türkçe
- **Sadeleştirilmiş Ayarlar ve Gezinme (`src/settings_ui.cpp`, `src/runtime.cpp`, `src/core.hpp`):** Yerel **Seçenekler → LfsPad** ekranı 13 ana satır + 4 sağ aksiyon butonu (*Tuş atamaları*, *Sürüş kısayolları*, *Sürüş hissi ve titreşim*, *Titreşimi test et*) + `Kaydet`/`İptal` şeklinde toparlandı. *Direksiyon ölü bölgesi* ve *Titreşim profili* ayarları *Sürüş hissi ve titreşim* alt sayfasına taşındı.
- **Odaklı Sürüş Kısayolları (`src/driving_shortcuts.hpp`):** 50 sürüş komutu 3 kategoride (*Işıklar*, *Görüş / HUD*, *Yarış ve Pit*) 22 temel komuta düşürüldü, Hızlı İşlem Merkezi (`Back + LB/RB`) 4 sekmeye indirildi ve eski INI dosyalarındaki kaldırılan komutlar hata vermeden `off` olarak çevrildi.
- **Tekil Yapılandırma ve Otomatik Geçiş (`src/config.cpp`, `src/driving_presets.hpp`):** 3 yuvalı oyuncu/araç profili sistemi yerine tekil `[General]` + `[Input]` yapısına geçildi; eski `InputMonitor=2/3` ayarları otomatik olarak `TelemetryHud=1` olarak taşındı.
- **Kaldırılan Gereksiz Ekstralar:** Özel *Menü kısayolları* (`Back + D-pad`), *Kontrolcü Testi* sihirbazı ve canlı giriş çubukları (*Titreşimi test et* ve *Telemetri HUD* korundu), *Jiroskop ile yönlendirme*, eski `PlayStation3SonyDriver` INI seçeneği ve kurulum aracındaki *Ayarları Yedekle / Geri Yükle* butonları kaldırıldı.
- **LFS `0.8D` ve Tanılama:** Tam Live for Speed `0.8D` desteği (`B6C35684…D9994A`), AoB imza tarayıcısı, sanal klavye ve kurulum Tanılama/Onarım araçları eksiksiz korundu.

---

## [v1.0.5.1] — 2026-12-14

### English
- **On-screen keyboard mouse-move guard (`src/core.hpp`, `src/runtime.cpp`):** `WM_MOUSEMOVE` inside `overlayTargets` / `overlayShield` no longer triggers a switch to `KeyboardMouse` mode, preventing cursor movement across keys from closing the auto-opened virtual keyboard.
- **Auto-clutch AoB fallback (`src/core.hpp`, `src/menu_nav.cpp`):** Added `findAutoClutchItemIndex()` so `nativeClutchItem()` still locates the native Auto-clutch checkbox (`type == 23` + `autoClutchCallback`) on future LFS builds even if `autoClutchValue` is `0`.
- **Tests & `0.8D` verification (`tests/core_tests.cpp`):** Added regression checks for overlay mouse moves, `findAutoClutchItemIndex()`, and `1.0.5.1` versioning, and removed a duplicate assertion line. Full LFS `0.8D` (`B6C35684…D9994A`) support remains active.

### Türkçe
- **Ekran klavyesi fare hareketi koruması (`src/core.hpp`, `src/runtime.cpp`):** `overlayTargets` / `overlayShield` alanları içindeki `WM_MOUSEMOVE` olayları artık `KeyboardMouse` moduna geçişi tetiklemiyor; böylece sanal klavyede tuşlar arasında imleç gezdirirken otomatik klavye kapanmıyor.
- **Otomatik debriyaj AoB yedeği (`src/core.hpp`, `src/menu_nav.cpp`):** `findAutoClutchItemIndex()` eklendi; böylece gelecekteki LFS sürümlerinde `autoClutchValue` `0` olsa bile `nativeClutchItem()` yerel Otomatik debriyaj öğesini (`type == 23` + `autoClutchCallback`) bulmaya devam eder.
- **Testler ve `0.8D` doğrulaması (`tests/core_tests.cpp`):** Overlay fare hareketi, `findAutoClutchItemIndex()` ve `1.0.5.1` sürüm doğrulaması için birim testleri eklendi; yinelenen kontrol satırı temizlendi. Tam LFS `0.8D` (`B6C35684…D9994A`) desteği korunmaktadır.

---

## [v1.0.5] — 2026-12-12

### English
- **Live for Speed `0.8D` (32-bit) support (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `src/lfs_scanner.hpp`):** Added the verified build profile (SHA-256 `B6C35684…D9994A`; all 51 RVAs identical to `0.8C45`). The AoB scanner now also discovers `autoClutchValue`.
- **Controller Check:** added clickable `Back` / `Restart` buttons and Esc/Cancel handling so the dialog can no longer soft-lock.
- **On-screen keyboard:** mouse clicks on the overlay no longer count as physical input that closes it.
- **Updater:** safe-exit detection works from the Main Menu even when InSim is disconnected (no more 45 s wait).
- **Esc / Cancel** now works in binding capture, profile naming, unsaved-changes prompt and update dialogs.
- **Multi-column lists:** row-indexed scrollbar grids are detected correctly.
- **Colour slider drag** uses the synthetic cursor helper; **InSim** UDP drain raised to 64 reads per frame.
- **Shutdown:** steering/pedal state and trigger feedback are fully reset on unload; packaging cleans stale folders.

### Türkçe
- **Live for Speed `0.8D` (32-bit) desteği:** Doğrulanmış yapı profili eklendi (SHA-256 `B6C35684…D9994A`; 51 RVA'nın tamamı `0.8C45` ile aynı). AoB tarayıcı artık `autoClutchValue` değerini de buluyor.
- **Kontrolcü testi:** Tıklanabilir `Geri` / `Yeniden başlat` düğmeleri ve Esc/İptal desteği eklendi; pencere artık kilitlenmiyor.
- **Ekran klavyesi:** Overlay üzerindeki fare tıklamaları klavyeyi kapatmıyor.
- **Güncelleyici:** InSim bağlı değilken Ana Menü'de güvenli çıkış algılanıyor (45 sn bekleme kalktı).
- **Esc / İptal:** Tuş atama, profil adı, kaydedilmemiş değişiklik ve güncelleme pencerelerinde çalışıyor.
- **Çok sütunlu listeler:** Satır indeksli kaydırma çubuğu ızgaraları doğru algılanıyor.
- **Renk kaydırıcısı** sentetik imleç yardımcısını kullanıyor; **InSim** UDP okuma sınırı 64'e çıkarıldı.
- **Kapanış:** Direksiyon/pedal durumu ve tetik geri bildirimi tamamen sıfırlanıyor; paketleme eski klasörleri temizliyor.

---
## [v1.0.4.1] — 2026-12-11

### English
- **AoB discovery & list navigation fixes (`src/lfs_scanner.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - Added structural scrollbar (`type == 42`) fallback list detection for single-column and grid lists even when list callbacks are absent, plus optional AoB anchors for `modsListCallback`, `replaysListCallback`, `serversListCallback`, `controlsTabCallback`, `controlsAssignCallback`, `nativeTextDialog`, `modsSearchClearCallback`, `autoClutchCallback`, and `garage*` callbacks.
  - Stopped `layoutChanged` from hijacking focus back into a list when focus was moved outside the list (such as Search, Refresh, or Back).
  - Aligned `positionListPointer()` with `ClientToScreen` + `SetCursorPos` and tracked actual OS-snapped cursor positions with DPI-safe tolerance so synthetic `WM_MOUSEMOVE` events on mixed-DPI displays never trigger false Mouse/Keyboard mode switches.
  - Preserved focus on the same native control across dynamic `raceMenu` updates without cancelling `finishHold` or resetting `ButtonGate`.
- **Input, profile state & HUD overlay fixes (`src/runtime.cpp`, `src/hud.cpp`, `src/player_profiles.hpp`):**
  - Armed split pedals (`pedalsArmed`) within the trigger deadzone threshold (`max(30, round(triggerDeadzone * 255))`) instead of requiring exact zero.
  - Separated `onTrackBase` from `quickButtonSupported` so non-PlayStation DirectInput controllers can use direct D-pad driving shortcuts without enabling Quick Hub chords.
  - Cleared `lastCarCode` after discarding settings and restored `savedProfilesSnapshot` when no changes were made so `AutoCarProfile` immediately re-applies cleanly on Settings close.
  - Added a screen-covering dim backdrop and `nextOverlayShield` to `drawControllerCheck()` to block click-through to underlying LFS Options controls.
  - Added `profilesHaveUnsavedChanges()` so preview-browsing unused Player Profile slots and returning to the original slot no longer triggers a spurious "Unsaved changes" prompt.
- **Updater, installer & diagnostics fixes (`src/runtime.cpp`, `tools/update.ps1`, `tools/install-common.ps1`, `tools/setup/LfsPadInstaller.cs`):**
  - Removed the `sim.mode == 0` bypass in `safeUpdateExit` so in-game updates never exit LFS mid-race.
  - Updated `tools/update.ps1` to validate and invoke the staged `$stage\install.ps1` instead of the older installed copy.
  - Staged worker scripts via raw byte reads/writes (`[IO.File]::WriteAllBytes`) in `Add-UpdateWorkerChanges` so ZIP-extracted scripts never inherit `Zone.Identifier` ADS under `-ExecutionPolicy RemoteSigned`.
  - Tracked `outSimNeedsRepair` (`OutSim Mode 0` in `cfg.txt`) inside `LfsPadInstaller.Diagnose()` and included it in `report.CanRepair`.

### Türkçe
- **AoB tarama ve liste gezinimi düzeltmeleri (`src/lfs_scanner.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - Liste geri çağrıları bulunamadığında bile tek sütunlu ve ızgara listeleri algılayan yapısal kaydırma çubuğu (`type == 42`) yedeği ile `modsListCallback`, `replaysListCallback`, `serversListCallback`, `controlsTabCallback`, `controlsAssignCallback`, `nativeTextDialog`, `modsSearchClearCallback`, `autoClutchCallback` ve `garage*` geri çağrıları için isteğe bağlı AoB imzaları eklendi.
  - Odak liste dışındayken (Ara, Yenile, Geri gibi butonlarda) `layoutChanged` olayının odağı tekrar liste içine çekmesi engellendi.
  - `positionListPointer()` işlevi `ClientToScreen` + `SetCursorPos` ile hizalanıp DPI toleranslı gerçek imleç konumu takibi eklendi; karma DPI çoklu monitörlerde sentetik `WM_MOUSEMOVE` olaylarının yanlışlıkla Klavye/Fare moduna geçmesi önlendi.
  - Dinamik `raceMenu` düzen değişikliklerinde aynı yerel öğede odak korunarak `finishHold` iptalinin ve `ButtonGate` sıfırlamasının önüne geçildi.
- **Giriş, profil durumu ve HUD katmanı düzeltmeleri (`src/runtime.cpp`, `src/hud.cpp`, `src/player_profiles.hpp`):**
  - Ayrık pedal kilidi (`pedalsArmed`), tetikler tam `0` olmak yerine ölü bölge eşiği (`max(30, round(triggerDeadzone * 255))`) içindeyken devreye girecek şekilde güncellendi.
  - `onTrackBase` ve `quickButtonSupported` ayrılarak PlayStation dışı DirectInput kontrolcülerde de Hızlı Menü çakışması olmadan doğrudan D-pad sürüş kısayollarının çalışması sağlandı.
  - Ayarlar kapatıldığında iptalde `lastCarCode` sıfırlanıp değişiklik yoksa `savedProfilesSnapshot` geri yüklenerek `AutoCarProfile` etkin araç profilinin anında yeniden uygulanması sağlandı.
  - `drawControllerCheck()` penceresine tam ekran karartma ve `nextOverlayShield` eklenerek alttaki yerel LFS Seçenekler öğelerine tıklama sızması engellendi.
  - Kullanılmayan Oyuncu Profili yuvalarına yalnızca önizleme amaçlı bakıp eski yuvaya dönüldüğünde oluşan sahte *"Kaydedilmemiş değişiklikler"* uyarısı `profilesHaveUnsavedChanges()` ile giderildi.
- **Güncelleyici, kurulum ve tanılama düzeltmeleri (`src/runtime.cpp`, `tools/update.ps1`, `tools/install-common.ps1`, `tools/setup/LfsPadInstaller.cs`):**
  - `safeUpdateExit` içindeki `sim.mode == 0` istisnası kaldırılarak oyun içi güncellemenin yarış ortasında LFS'yi kapatması önlendi.
  - `tools/update.ps1`, eski kurulu kopya yerine doğrulanmış aşamalı `$stage\install.ps1` betiğini çalıştıracak şekilde güncellendi.
  - `Add-UpdateWorkerChanges` içinde ham bayt kopyalama (`[IO.File]::WriteAllBytes`) kullanılarak ZIP'ten çıkan worker betiklerinin `-ExecutionPolicy RemoteSigned` altında `Zone.Identifier` ADS engeline takılması önlendi.
  - `LfsPadInstaller.Diagnose()` içinde `cfg.txt` dosyasındaki `OutSim Mode 0` durumu `outSimNeedsRepair` ile izlenip `report.CanRepair` koşuluna eklendi.

---

## [v1.0.4] — 2026-12-11

### English
- **Live for Speed `0.8C45` (32-bit) support (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `tests/core_tests.cpp`):** Added the full verified build profile (SHA-256 and all 51 menu, garage, list, native Options, and auto-clutch RVAs) for Live for Speed `0.8C45` so both `LfsPadSetup.exe` and the PowerShell installer recognize and install cleanly without falling back to AoB scan.
- **Complete `LfsPad.ini` default template (`LfsPad.ini`):** Documented all current `[General]` and `[Input]` settings (`AutoCarProfile`, `SteeringDeadzonePercent`, `RumbleMode`, `ThrottleCurve`, `BrakeCurve`, `TriggerDeadzonePercent`, `BrakeAssist`, `TriggerFeedback`, `GamepadLed`, `GyroSteering`) and updated the `InputMonitor` (`0..3`) and `SpeedSteering` (`0..3`) comments.
- **Running-game guard in Diagnostics (`tools/setup/LfsPadSetup.cs`):** Setup's **Diagnostics & Repair** dialog now polls `LFS.exe` live, displays a clear notice while the game is running, and disables **Repair Installation** and **Restore Config** until LFS closes.

### Türkçe
- **Live for Speed `0.8C45` (32-bit) desteği (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `tests/core_tests.cpp`):** Live for Speed `0.8C45` için SHA-256 imzası ve tüm 51 menü, garaj, liste, yerel Seçenekler ve otomatik debriyaj RVA adreslerini içeren doğrulanmış sürüm profili eklendi; kurulum aracı `0.8C45` üzerinde doğrudan doğrulanmış kurulum ve profil modunda çalışır.
- **Güncel `LfsPad.ini` varsayılan şablonu (`LfsPad.ini`):** Tüm yeni ayar anahtarları (`AutoCarProfile`, `SteeringDeadzonePercent`, `RumbleMode`, `ThrottleCurve`, `BrakeCurve`, `TriggerDeadzonePercent`, `BrakeAssist`, `TriggerFeedback`, `GamepadLed`, `GyroSteering`) varsayılan değerleriyle eklendi ve `InputMonitor` (`0..3`) ile `SpeedSteering` (`0..3`) açıklamaları güncellendi.
- **Tanılama ekranında açık oyun koruması (`tools/setup/LfsPadSetup.cs`):** Kurulumdaki **Tanılama ve Onarım** penceresi `LFS.exe` çalışırken uyarı gösterir ve oyun kapanana kadar **Kurulumu Onar** ile **Yedekten Yükle** butonlarını devre dışı bırakır.

---

## [v1.0.3] — 2026-12-07

### English
- **Security hardening (`src/updater.cpp`, `src/platform.cpp`, `src/menu_nav.cpp`, `tools/setup/LfsPadInstaller.cs`, `tools/setup/LfsPadSetup.cs`, `tools/update.ps1`):** Added reparse-point/symlink validation for `update.ps1` and `LfsPad.log`, strict parameter re-validation before launching the update worker, bounded 64 KB log tail reading + full `AssertSafePath` checks in Diagnostics, hardlink-safe atomic `File.Replace` in INI Backup/Restore with a 1 MB limit, explicit `Windows\explorer.exe` / `LFS.exe` path validation, and foreground-window guards on synthetic wheel and list-pointer input.
- **Stable update channel & maintenance fixes (`src/update_check.hpp`, `tools/update.ps1`, `src/runtime.cpp`, `tools/setup/LfsPadSetup.cs`, docs, CI):** Prevented stable `1.x` installations from being offered future pre-releases, cleaned up remaining in-game cursor label text, polished setup UI and documentation links, and pinned `actions/checkout` by commit SHA in CI.

### Türkçe
- **Güvenlik sertleştirmeleri (`src/updater.cpp`, `src/platform.cpp`, `src/menu_nav.cpp`, `tools/setup/LfsPadInstaller.cs`, `tools/setup/LfsPadSetup.cs`, `tools/update.ps1`):** `update.ps1` ve `LfsPad.log` için symlink/reparse-point doğrulaması, güncelleyici başlatılmadan önce sıkı parametre kontrolü, Tanılama ekranında tam `AssertSafePath` denetimi ile 64 KB sınırlı günlük kuyruk okuma, INI yedekleme/geri yüklemede 1 MB sınırı ve hardlink-güvenli `File.Replace`, açık `Windows\explorer.exe` / `LFS.exe` yol doğrulaması ile sentetik tekerlek ve liste imleci girdilerine ön-plan pencere koruması eklendi.
- **Kararlı güncelleme kanalı ve bakım düzeltmeleri (`src/update_check.hpp`, `tools/update.ps1`, `src/runtime.cpp`, `tools/setup/LfsPadSetup.cs`, belgeler, CI):** Kararlı `1.x` sürümlerinin ilerideki `prerelease` sürümleri otomatik önermemesi sağlandı, oyun içi kalan eski imleç metni güncellendi, kurulum arayüzü ve belge bağlantıları temizlendi, CI `actions/checkout` adımı sabit commit SHA'sına bağlandı.

---

## [v1.0.2] — 2026-12-07

### English
- **Native single-window Windows setup UI (`tools/setup/LfsPadSetup.cs`):** Replaced the custom multi-step dark sidebar/card wizard with a compact native Windows setup dialog (`520 × 326`, system font and colors, native `TextBox`, `Button`, `ComboBox`, `LinkLabel`, and `ProgressBar`), refactored **Diagnostics & Repair** and **Licenses** dialogs to match, and removed leftover legacy copy.
- **Running-game guard & post-install launch:** Setup now monitors whether `LFS.exe` is running in the target folder (disabling Install/Update/Uninstall with a clear notice until LFS closes) and adds an optional **Launch Live for Speed on exit** checkbox when finished.

### Türkçe
- **Saf yerel Windows kurulum arayüzü (`tools/setup/LfsPadSetup.cs`):** Çok adımlı koyu yan panel ve kart tabanlı sihirbaz kaldırılarak doğrudan oyun klasörü seçimi, tek satır doğrulama durumu ve sade özet sunan kompakt yerel Windows kurulum penceresine (`520 × 326`) geçildi; **Tanılama / Onarım** ve **Lisanslar** pencereleri de aynı yerel düzene uyarlanıp eski metin artıkları temizlendi.
- **Açık oyun uyarısı ve kurulum sonrası başlatma:** Seçili klasördeki `LFS.exe` çalışıyorsa oyun kapanana kadar tek satır kırmızı uyarı gösterilir ve kurulum/güncelleme bitiminde isteğe bağlı *"Kapatırken Live for Speed'i başlat"* seçeneği sunulur.

---

## [v1.0.1] — 2026-12-07

### English
- **Tactile driving rumble curve & hysteresis (`src/rumble.hpp`):** Added `shapeDrivingMotor()` spin-up response shaping so light engine, road, and slip feedback rises cleanly above ERM motor deadbands even at the default 50% strength, boosted InSim fallback texture when `OutSim` is unavailable, and filtered tiny motor noise (`rumbleChangeDeadband = 512`) inside `rumbleWriteDue()` so drivers are not re-triggered 50 times/sec on negligible changes.
- **DirectInput haptic fallback (`src/controllers.cpp`):** Allowed mapped SDL gamepads whose `SDL_RumbleGamepad()` returns unsupported to fall back cleanly once to `SDL_OpenHapticFromJoystick` / `SDL_PlayHapticRumble`.
- **Automatic `OutSim` setup in `cfg.txt` (`tools/setup/LfsPadInstaller.cs`, `tools/install-common.ps1`, `tools/install.ps1`, `tools/uninstall.ps1`):** When `OutSim Mode 0` is detected in the game folder's `cfg.txt`, Install / Update / Repair automatically configures `OutSim Mode 2`, `OutSim Delay 1`, `OutSim IP 127.0.0.1`, `OutSim Port 30001`, and `OutSim Opts 1ff` (preserving custom `OutSim` configurations untouched and reverting `OutSim Mode` back to `0` on Uninstall when owned by LfsPad).

### Türkçe
- **Daha belirgin sürüş titreşimi ve yazma filtresi (`src/rumble.hpp`):** Düşük motor seviyelerinin varsayılan %50 şiddette bile fiziksel ERM motorların ölü eşiğinin üzerinde kalması için `shapeDrivingMotor()` eğrisi eklendi; `OutSim` kapalıyken çalışan InSim yedeğinin sürüş titreşimi güçlendirildi ve `rumbleWriteDue()` içine `512` (~%0,78) değişim eşiği eklenerek gereksiz 50 Hz yeniden tetiklemeler azaltıldı.
- **DirectInput dokunsal yedek yolu (`src/controllers.cpp`):** `SDL_RumbleGamepad()` desteği dönmeyen eşlenmiş kontrolcülerde tek seferlik `SDL_OpenHapticFromJoystick` / `SDL_PlayHapticRumble` yedeği devreye alındı.
- **Otomatik `cfg.txt` OutSim kurulumu (`tools/setup/LfsPadInstaller.cs`, `tools/install-common.ps1`, `tools/install.ps1`, `tools/uninstall.ps1`):** Oyun klasöründeki `cfg.txt` dosyasında `OutSim Mode 0` varsa kurulum, güncelleme ve onarım sırasında otomatik olarak `OutSim Mode 2`, `OutSim Delay 1`, `OutSim IP 127.0.0.1`, `OutSim Port 30001` ve `OutSim Opts 1ff` etkinleştirilir; kullanıcının özel `OutSim` ayarı varsa dokunulmaz ve kaldırmada LfsPad tarafından açılan `OutSim Mode` geri `0` yapılır.

---

## [v1.0.0] — 2026-12-07

### English
- **First full release (`v1.0.0`):** Promotes everything from `v0.1.0`–`v0.13.1` to stable `1.0.0`, including native 3-column **Options → LfsPad** integration, automatic Mouse/Keyboard ↔ Gamepad handoff, instant right-stick cursor with hover precision, `LT`/`RT` list paging & accelerated sliders, universal virtual keyboard across every LFS text box, wheelbase-scaled steering assist + Drift mode, Soft-ABS + pedal curves, Xbox Impulse Triggers, USB DualSense adaptive triggers/LED/gyro, 50 driving shortcuts + Quick Hub, AoB fallback, and SHA-256 verified updates.
- **Documentation & CI polish:** Rewrote `README.md` / `README.en.md` cleanly (English first, Turkish below), updated `docs/assets/banner.svg`, added 3 real LFS `0.8C43` screenshots, updated `tests/install_tests.ps1` so GitHub Actions CI passes cleanly without a local `LFS.exe`, and marked all `0.x` releases as pre-releases.

### Türkçe
- **İlk tam sürüm (`v1.0.0`):** Yerel 3 sütunlu **Seçenekler → LfsPad** menüsü, otomatik Klavye/Fare ↔ Gamepad geçişi, sağ analogla anında imleç, `LT`/`RT` sayfalama, tüm yazı alanlarında otomatik açılan Türkçe Q / İngilizce sanal klavye, dingil mesafesine duyarlı direksiyon yardımı + Drift modu, pedal eğrileri, Soft-ABS, Xbox Impulse Triggers, USB DualSense adaptif tetik/LED/jiroskop, 50 sürüş kısayolu + Hızlı Menü, AoB yedek taraması ve SHA-256 doğrulamalı güncelleme altyapısı `1.0.0` kararlı sürümünde toplandı.
- **Belge, ekran görüntüsü ve CI güncellemeleri:** `README.md` sayfası baştan yazıldı (üstte İngilizce, altta doğal Türkçe), `banner.svg` güncellendi, gerçek `LFS 0.8C43` ekran görüntüleri eklendi, `tests/install_tests.ps1` GitHub Actions üzerinde sorunsuz geçecek şekilde uyarlandı ve `1.0.0` öncesi tüm sürümler `pre-release` olarak işaretlendi.

---

## [v0.13.1] — 2026-12-07

### Türkçe
- **Modlar menüsü kendiliğinden kayma/salınım hatası giderildi (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - Çok satırlı fare tekerleği adımlarında hedefi aşmayı algılayıp sonsuz yukarı/aşağı salınımı durduran `listScrollComplete()`, `listScrollReversed()` ve yön sabitlemesi (`scrollDirection`, maksimum `16` adım sınırı) eklendi.
  - Fiziksel fare/klavye kullanıldığında `cancelListScroll()` ve `allowAutoScroll` korumasıyla istenmeyen otomatik kaydırma tamamen engellendi; `handleMenuNavigation()` yalnızca `gamepadMenuActive` iken çalışıyor.
- **Tüm LFS metin giriş alanları için evrensel sanal klavye (`src/core.hpp`, `src/menu_nav.cpp`, `src/keyboard.cpp`, `src/runtime.cpp`):**
  - `isNativeInlineTextField()` ile standart `nativeTextDialog` pencereleri, `ISS_TEXT_ENTRY` sohbet/InSim kutuları, Modlar **Ara/Yazar** alanları ve Çoklu Oyuncu **Sunucular Ara** kutusu dahil LFS'nin merkezi editöründeki (`type == 14/22`, `extra <= 96`) tüm yazı alanları kapsandı (statik `extra == 0xFFFFFFFF` etiketler hariç tutulur).
  - `keyboardTopPosition()` ile Sunucular arama kutusu gibi ekranın alt kısmındaki alanların üstünde akıllı yerleşim sağlandı; `recordSyntheticKey()`/`isRecentSyntheticKey()` ve `VK_PACKET` korumasıyla sanal klavyeden yazarken `WM_CHAR` olaylarının gamepad modunu kapatması önlendi.

### English
- **Fixed Mods menu auto-scrolling & oscillation (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - Added `listScrollComplete()`, `listScrollReversed()`, fixed-direction scrolling (`scrollDirection`), and a 16-step cap so multi-row wheel jumps in the Mods grid stop cleanly on overshoot instead of oscillating indefinitely up and down.
  - Guarded automatic scroll restoration with `allowAutoScroll`, cancelled active scrolls with `cancelListScroll()` on physical keyboard/mouse input, and gated `handleMenuNavigation()` on `gamepadMenuActive`.
- **Universal on-screen virtual keyboard across all LFS text fields (`src/core.hpp`, `src/menu_nav.cpp`, `src/keyboard.cpp`, `src/runtime.cpp`):**
  - Added `isNativeInlineTextField()` to detect every active LFS text editor (`type == 14/22`, `extra <= 96`) across `nativeTextDialog` modals, `ISS_TEXT_ENTRY` chat/InSim prompts, Mods **Search/Author**, and Multiplayer **Servers Search** while excluding static labels (`extra == 0xFFFFFFFF`).
  - Added `keyboardTopPosition()` so bottom-edge fields (such as Servers Search) dock the virtual keyboard cleanly above the text box, and added `recordSyntheticKey()`/`isRecentSyntheticKey()` + `VK_PACKET` guards so typing with the virtual keyboard never triggers a false switch to `KeyboardMouse` mode.

---

## [v0.13.0] — 2026-12-07

### Türkçe
- **Otomatik Klavye / Fare ↔ Gamepad menü geçişi (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - Menüde fiziksel fare hareketi (`>= 8 px`), tıklama, tekerlek veya klavye yazımı algılandığında (`MenuInputMode`, sentetik `0x4C465350` girişlerinden ayırt edilerek) LfsPad'in yeşil odak çerçevesi, alt köşe ipuçları, imleç modu ve otomatik ekran klavyesi anında gizleniyor/devre dışı kalıyor.
  - Gamepad'e tekrar dokunulduğunda odak anında farenin üzerindeki LFS düğmesine senkronize olarak uyanıyor; ilk `A` uyanışı yanlışlıkla alttaki düğmeye basmaması için yalnızca odağı uyandırıyor. Pistte sürüş (direksiyon, gaz/fren, titreşim) klavye/fare kullanımından etkilenmez.
- **Daha Akıcı Menü Gezinimi (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - **Sağ analogla anında imleç:** Standart menülerde `R3` basmadan sağ analoğu oynatınca imleç açılıyor; D-pad/sol analoga basınca en yakın/üzerindeki düğmede tekrar odak moduna dönülüyor (`R3` kalıcı aç/kapa olarak devam eder).
  - **Düğme üstü imleç hassasiyeti:** İmleç bir LFS düğmesinin üzerindeyken hız `%52` yumuşatılıyor ve düğme etrafında vurgu gösteriliyor.
  - **Listelerde `LT`/`RT` sayfalama ve hızlı kaydırıcılar:** Uzun listelerde **`LT`/`RT`** önceki/sonraki sayfaya atlar; LFS ve LfsPad kaydırıcılarında `LT`/`RT` ve basılı tutma ivmelenmesiyle hızlı ayar yapılır; `neighbour()` odak bulma çapraz/dar düzenler için iyileştirildi.

### English
- **Automatic Keyboard / Mouse ↔ Gamepad menu handoff (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - Physical mouse movement (`>= 8 px`), clicks, scroll wheel, or keyboard typing (`MenuInputMode`, distinguished from LfsPad's `0x4C465350` synthetic input) automatically hides the green focus frame, corner hints, cursor overlay, and automatic on-screen keyboard in menus while leaving on-track driving uninterrupted.
  - Touching any gamepad input wakes menu navigation onto the button under the pointer, with confirm wake safety so an initial `A` wake does not trigger an unintended click.
- **Smoother Menu Ergonomics (`src/core.hpp`, `src/menu_nav.cpp`, `src/runtime.cpp`):**
  - **Instant right-stick cursor:** Moving the right stick in menus enables pointer mode automatically without clicking `R3`; moving the left stick or D-pad returns to Focus mode on the hovered/nearest item (`R3` remains available to lock/toggle cursor mode).
  - **Hover precision slowdown:** Slows cursor movement to `52%` and highlights buttons cleanly when hovering over them.
  - **`LT`/`RT` list paging, accelerated sliders & smoother `neighbour()`:** Jump pages in long lists with **`LT`/`RT`**, adjust sliders with 5x `LT`/`RT` steps and held acceleration, and enjoy smoother irregular grid navigation.

---

## [v0.12.2] — 2026-12-07

### Türkçe
- **Xbox WGI / XInput titreşim çakışması giderildi (`src/controllers.cpp`):** Xbox One / Series kollarında tetik titreşimi aktifken gövde motoru güncellemeleri (`setControllerVibration`) doğrudan `Windows.Gaming.Input` (`put_Vibration`) üzerinden dört motoru birlikte yazar; `XInputSetState` çağrısının tetik motorlarını kesmesi önlendi.
- **Doğru WGI tetik tespiti (`src/controller_axes.hpp`, `src/controllers.cpp`):** `Windows.Gaming.Input.RawGameController` donanım VID/PID kontrolü eklendi; tetik motoru olmayan XInput ve **Xbox 360** kolları artık **Pedal ve donanım** ekranında tetik titreşimi destekliymiş gibi görünmüyor.
- **Alt+Tab / odak kaybında anında tetik sıfırlama (`src/controllers.hpp`, `src/controllers.cpp`, `src/runtime.cpp`):** `stopAllTriggerFeedback()` eklendi; ana motorlar sıfır olsa bile `WM_ACTIVATEAPP` ve kapanışta DualSense adaptif tetik direnci ile Xbox tetik titreşimi anında bırakılıyor.

### English
- **Unified Xbox WGI / XInput rumble (`src/controllers.cpp`):** While Xbox One / Series trigger vibration is active, main motor updates route through `Windows.Gaming.Input` (`put_Vibration`) so `XInputSetState` never resets trigger motors mid-effect.
- **Accurate WGI Impulse Trigger detection (`src/controller_axes.hpp`, `src/controllers.cpp`):** Added `RawGameController` VID/PID probing so non-Impulse XInput and **Xbox 360** pads no longer falsely advertise trigger haptics in **Pedals & haptics**.
- **Immediate focus-loss trigger release (`src/controllers.hpp`, `src/controllers.cpp`, `src/runtime.cpp`):** Added `stopAllTriggerFeedback()` on `WM_ACTIVATEAPP` and shutdown so DualSense adaptive trigger resistance and Xbox trigger rumble clear immediately on Alt+Tab even when main motors are idle.

---

## [v0.12.1] — 2026-12-07

### Türkçe
- **Hızlı Menü onay bildirimi (`src/runtime.cpp`):** Kilitlenebilir Hızlı Menü açıkken kritik sürüş kısayollarının (`Pite dön / Garaj`, `Aracı sıfırla`, `Yarışı yeniden başlat`) *"Onay için tekrar bas"* uyarısı artık Hızlı Menü üzerine doğru biçimde çiziliyor.
- **Xbox Impulse Triggers (WGI) ve tetik titreşimi optimizasyonu (`src/controllers.hpp`, `src/controllers.cpp`, `src/runtime.cpp`):**
  - `combase.dll` üzerinden dinamik `Windows.Gaming.Input` (`put_Vibration`) desteği eklenerek XInput Xbox One / Series kollarında **Impulse Triggers** etkinleştirildi (mevcut gövde motor seviyelerini koruyarak).
  - Menülerde ve boştayken her karede `SDL_RumbleGamepadTriggers()` çağrılması kaldırıldı; sıfırlama yalnızca geçişlerde bir kez gönderiliyor.
- **Jiroskop cihaz izolasyonu, L3/R3 çakışma çözümü ve temiz kapanış (`src/controller_axes.hpp`, `src/platform.cpp`, `src/runtime.cpp`):**
  - `gyroSteeringAxis` cihaz kimliğiyle (`XInput` / `VID/PID`) izole edildi ve direksiyon asistanı öğrenmesi için jiroskop katkısı eğriden önce kaydedildi.
  - Hızlı İşlem tuşu `L3` seçiliyken jiroskop sıfırlama otomatik olarak `R3`’e kaydırıldı (`gyroRecenterButtonMask`).
  - `WM_ACTIVATEAPP` ve `shutdownRuntime` çıkışında `pedalConfig` ve `gyroSteeringAxis` temizleniyor.
- **Araç devir ölçeklemesi ve donanım teşhis satırı (`src/car_specs.hpp`, `src/rumble.hpp`, `src/settings_ui.cpp`):**
  - 20 resmi LFS aracı için gerçek devir kırmızı çizgisi (`BF1`, `FO8`, `MRT`, `XFG` vb.) eklendi; telemetri HUD RPM çubuğu ve kontrolcü LED turuncu vites eşiği araca göre dinamik ölçekleniyor.
  - **Pedal ve donanım** sayfası artık bağlı kolun gerçek yeteneklerini (USB DualSense, PlayStation Bluetooth kısıtı, Xbox WGI, XInput), geçerli jiroskop sıfırlama tuşunu (`L3`/`R3`) ve `SplitTriggers=0` uyarı notunu gösteriyor.

### English
- **Quick Menu confirmation toast (`src/runtime.cpp`):** Confirmation prompts (*"Press again to confirm: ..."*) triggered from inside the sticky Quick Menu now render properly over the Quick Menu overlay.
- **Xbox Impulse Triggers (WGI) & trigger rumble throttling (`src/controllers.hpp`, `src/controllers.cpp`, `src/runtime.cpp`):**
  - Added dynamic `Windows.Gaming.Input` (`combase.dll`) trigger vibration alongside main rumble motors for Xbox One / Series controllers under XInput.
  - Eliminated idle/menu per-frame `SDL_RumbleGamepadTriggers()` calls; zero resets now fire once on transitions.
- **Gyro device isolation, L3/R3 conflict fix & clean reset (`src/controller_axes.hpp`, `src/platform.cpp`, `src/runtime.cpp`):**
  - Device-isolated `gyroSteeringAxis` by controller (`XInput` / `VID/PID`) and captured blended gyro input before steering curve/assist learning.
  - Automatically moves gyro recenter to `R3` when `QuickButton` uses `L3`, and clears `pedalConfig` / `gyroSteeringAxis` on focus loss and shutdown.
- **Per-car RPM scaling & live hardware UI readout (`src/car_specs.hpp`, `src/rumble.hpp`, `src/settings_ui.cpp`):**
  - Added official LFS redline thresholds across all 20 cars (`BF1`, `MRT`, `FO8`, `XFG`, etc.) for accurate Telemetry HUD RPM bar and RGB LED shift color scaling.
  - **Pedals & haptics** now reports live connected controller capabilities (USB DualSense, PlayStation Bluetooth notice, Xbox WGI, XInput), the active recenter button (`L3`/`R3`), and a warning if Split pedals is off.

---

## [v0.12.0] — 2026-12-07

### Türkçe
- **Paket A — Gaz ve fren eğrileri + Soft-ABS fren kilitleme desteği (`src/controller_axes.hpp`, `src/platform.cpp`, `src/player_profiles.hpp`, `src/config.cpp`, `src/runtime.cpp`):**
  - Ayrık gaz ve fren tetikleri (`RT`/`LT`) için bağımsız **Gaz eğrisi** (`Doğrusal / Yumuşak / Kademeli`), **Fren eğrisi** (`Doğrusal / Yumuşak / Kademeli`) ve **Tetik ölü bölgesi** (`0–15%`) eklendi.
  - `OutSim` ön tekerlek kilitleme verisiyle fren basıncını kademeli modüle eden isteğe bağlı **Fren kilidi desteği (Soft-ABS)** (`BrakeAssist`) eklendi; tüm ayarlar profil ve araç bazında saklanır.
- **Paket B — DualSense / DualShock 4 / Xbox tetik titreşimi, RGB LED ve jiroskop direksiyon (`src/controllers.hpp`, `src/controllers.cpp`, `src/rumble.hpp`, `src/runtime.cpp`):**
  - SDL3 üzerinden destekleyen kontrolcülerde sol tetik fren kilidi/sağ tetik patinaj geribildirimi (`SDL_RumbleGamepadTriggers` + DualSense `SDL_SendGamepadEffect`), vites/devir/pit/ABS renkli LED çubuğu (`SDL_SetGamepadLED`) ve `L3` ile sıfırlanabilen isteğe bağlı **Jiroskop direksiyon** (`SDL_SENSOR_GYRO`) eklendi.
- **Paket C — Pedal ve donanım alt sayfası, hazır şablonlar, vites/devir göstergesi ve INI yedekleme (`src/driving_presets.hpp`, `src/settings_ui.cpp`, `src/hud.cpp`, `tools/setup/LfsPadInstaller.cs`, `tools/setup/LfsPadSetup.cs`):**
  - Yeni **Pedal ve donanım** alt sayfası ve 4 tek tıkla uygulanabilir sürüş şablonu (**Yol / GT**, **Formula**, **Drift**, **Ham (Saf)**) eklendi.
  - Canlı telemetri HUD'una kompakt **Devir (Shift-Light) + Vites (`R/N/1..7`) + `PIT` + Soft-ABS** göstergeleri eklendi.
  - `LfsPadSetup` **Tanılama ve Onarım** penceresine **Ayarları Yedekle / Yedekten Yükle** (`ExportConfig` / `ImportConfig`) işlevi eklendi.
- **Paket D — GitHub Actions CI/CD ve belge güncellemesi (`.github/workflows/ci.yml`, `README.md`, `README.en.md`, `KONTROLLER.md`, `CONTROLS.md`, `ARCHITECTURE.md`, `VALIDATION.md`):**
  - Windows CI iş akışı (otomatik DLL/test/Setup EXE derlemesi ve sürüm etiketi yayınlama) eklendi; tüm Türkçe ve İngilizce kullanıcı/mimari/doğrulama belgeleri `v0.10.0`–`v0.12.0` özellikleriyle güncellendi.

### English
- **Package A — Throttle & brake curves + optional Soft-ABS lockup assist (`src/controller_axes.hpp`, `src/platform.cpp`, `src/player_profiles.hpp`, `src/config.cpp`, `src/runtime.cpp`):**
  - Added independent **Throttle curve** (`Linear / Soft / Progressive`), **Brake curve** (`Linear / Soft / Progressive`), and **Trigger deadzone** (`0–15%`) shaping on split DirectInput pedals.
  - Added optional **Soft-ABS assist** (`BrakeAssist`) modulating peak brake output on `OutSim` front wheel lockup, stored per player profile and car mapping.
- **Package B — DualSense / DualShock 4 / Xbox trigger haptics, RGB LED & gyro steering (`src/controllers.hpp`, `src/controllers.cpp`, `src/rumble.hpp`, `src/runtime.cpp`):**
  - Added trigger haptics (`SDL_RumbleGamepadTriggers` + DualSense adaptive resistance/ABS pulse via `SDL_SendGamepadEffect`), shift/RPM/pit/ABS RGB LED bar feedback (`SDL_SetGamepadLED`), and optional **Gyro steering** (`SDL_SENSOR_GYRO`, recenter with `L3`).
- **Package C — Pedals & haptics UI, driving presets, shift-light HUD & setup INI backup (`src/driving_presets.hpp`, `src/settings_ui.cpp`, `src/hud.cpp`, `tools/setup/LfsPadInstaller.cs`, `tools/setup/LfsPadSetup.cs`):**
  - Added a **Pedals & haptics** settings sub-page with 4 one-click presets (**Road / GT**, **Formula**, **Drift**, **Raw**).
  - Enhanced the live driving telemetry HUD with an RPM shift-light strip, gear indicator (`R/N/1..7`), `PIT` badge, and Soft-ABS badge.
  - Added **Backup Config / Restore Config** (`ExportConfig` / `ImportConfig`) to the `LfsPadSetup` Diagnostics & Repair dialog.
- **Package D — GitHub Actions CI/CD & documentation sync (`.github/workflows/ci.yml`, `README.md`, `README.en.md`, `KONTROLLER.md`, `CONTROLS.md`, `ARCHITECTURE.md`, `VALIDATION.md`):**
  - Added automated Windows build/test/setup/release workflow and updated all TR/EN guides, architecture notes, and validation records through `v0.12.0`.

---

## [v0.11.0] — 2026-12-07

### Türkçe
- **Kilitlenebilir Hızlı Menü ve canlı ışık durumu (`src/runtime.cpp`, `src/hud.cpp`, `src/driving_shortcuts.hpp`):**
  - `Back` basılı tutulup açılan Hızlı Menüde `LB` / `RB` ile liste sekmelerinden birine geçildiğinde menü artık kilitleniyor (`sticky`); `Back` tuşunu bırakıp tek elle `D-pad` + `A` ile seçim yapılabiliyor (`B` veya `Back` ile kapatılır).
  - Işıklar ve Yarış sekmelerinde `IS_AII ShowLights` verisiyle anlık açık olan sinyaller, farlar, sis farları ve pit hız sınırlayıcı için yeşil durum noktası gösteriliyor.
- **50 sürüş kısayolu, selektör ve güvenli çift basma koruması (`src/driving_shortcuts.hpp`, `src/hud.cpp`, `src/runtime.cpp`):**
  - **Selektör (`head_flash`)**, **Pit hız sınırlayıcı (`/press l`)**, **Kontak / Motor (`/press i`)**, **Aracı sıfırla (`/press space`)** ve **F1–F8 Hızlı mesajlar** eklendi (toplam 50 komut, 4 kategori).
  - Pite dön (`Shift+P`), İzleyici (`Shift+S`), Aracı sıfırla (`Space`), Yeniden başlat oyu (`Shift+R`) ve Tekrarı izle (`1`) gibi kritik komutlar için 2 saniye penceresinde **çift basma (`2x`) onayı** (`DangerousShortcutGuard`) eklendi.
- **Yerel ayar ekranı iyileştirmeleri (`src/settings_ui.cpp`, `src/core.hpp`, `src/native_options.hpp`, `src/runtime_state.hpp`):**
  - **Sürüş kısayolları** sayfasında `X` tuşu ile kategoriler arasında hızlı atlama (`jumpDrivingShortcutCategory`), etkin olmayan mod bölümlerinin soluklaştırılması ve sağ bilgi sütununda odaklanan komutun kategori/tuş/onay detayı eklendi.
  - Eski ImGui tabanlı **Menü kısayolları** düzenleyicisi (`drawShortcutEditor`) kaldırılıp doğrudan LFS'nin yerel **Seçenekler** görünümüne (`paintMenuShortcutsSettings`) entegre edildi.

### English
- **Sticky Quick Hub & live light indicators (`src/runtime.cpp`, `src/hud.cpp`, `src/driving_shortcuts.hpp`):**
  - Switching tabs with `LB` / `RB` inside the Quick Hub now locks the panel open (`sticky`) so players can release `Back` and navigate comfortably with `D-pad` + `A` (dismissed with `B` or `Back`).
  - Added live green status dots in the Lights and Race tabs using real-time `IS_AII ShowLights` telemetry (indicators, beams, fog lights, pit limiter).
- **50 driving shortcuts, headlight flash & 2x safety guard (`src/driving_shortcuts.hpp`, `src/hud.cpp`, `src/runtime.cpp`):**
  - Added **Headlight flash (`head_flash`)**, **Pit speed limiter (`/press l`)**, **Ignition (`/press i`)**, **Reset car (`/press space`)**, and **F1–F8 Quick messages** (50 commands across 4 categories).
  - Added a 2-second **double-press (`2x`) confirmation guard** (`DangerousShortcutGuard`) for race-interrupting shortcuts (`enter_pits`, `spectate`, `reset_car`, `vote_restart`, `watch_replay`).
- **Native Options UI upgrades (`src/settings_ui.cpp`, `src/core.hpp`, `src/native_options.hpp`, `src/runtime_state.hpp`):**
  - Added `X` category jumping (`jumpDrivingShortcutCategory`), dimmed inactive D-pad/chord sections, and live slot details in **Driving shortcuts** settings.
  - Replaced the standalone ImGui **Menu shortcuts** popup (`drawShortcutEditor`) with a native LFS Options sub-page (`paintMenuShortcutsSettings`).

---

## [v0.10.0] — 2026-12-07

### Türkçe
- **Sürüş ve hissiyat paketi (`src/car_specs.hpp`, `src/steering_help.hpp`, `src/rumble.hpp`, `src/controller_axes.hpp`, `src/hud.cpp`):**
  - **Drift** direksiyon yardımı modu, 20 resmî LFS aracı için gerçek dingil mesafesi (`carWheelbase`) tabanlı Ackermann ölçeklemesi ve bağımsız direksiyon ölü bölgesi (`SteeringDeadzonePercent`) eklendi.
  - Ön fren kilitleme (**ABS**, ~18 Hz darbe) titreşim geri bildirimi ile **Dengeli / Tutuş + Fren / Tam** (`RumbleMode`) seçenekleri eklendi; motor alt eşik koruması (`rumbleMotorFloor`) uygulandı.
  - Araca göre otomatik profil geçişi (`AutoCarProfile`, `[CarProfiles]` INI bölümü) ve canlı sürüş telemetri göstergesi (`InputMonitor`: `Kapalı / Giriş / Telemetri / İkisi de`) eklendi.
- **Dayanıklılık, AoB tarayıcı ve saf C# kurulum motoru (`tools/setup/LfsPadInstaller.cs`, `tools/setup/LfsPadSetup.cs`, `src/lfs_scanner.hpp`, `src/menu_nav.cpp`, `src/settings_ui.cpp`):**
  - Kurulum/kaldırma/güncelleme/tanılama için `powershell.exe` bağımlılığı olmayan saf C# kurulum motoru (`LfsPadInstaller`) ve kurulum sihirbazına **Tanıla / Onar…** penceresi eklendi.
  - Bilinmeyen LFS sürümlerinde 22 temel yerel Seçenekler/menü RVA'sını çözen AoB PE32 `.text` tarayıcısı (`discoverLfsProfileFromImage`, `"auto (AoB)"`), kaydedilmemiş ayarlar çıkış uyarısı (`Kaydet ve çık / Vazgeç / Kal`) ve `menu_nav.cpp` tablo/etiket önbelleği eklendi.
- **Sürüş kısayolu ve DirectInput düzeltmeleri (`src/platform.cpp`, `src/controller_axes.hpp`, `src/driving_shortcuts.hpp`, `src/rumble.hpp`, `src/hud.cpp`, `src/runtime.cpp`):**
  - `c_dfDIJoystick2` (`DIDFT_ANYINSTANCE`) formatındaki buton indeksleme hatası giderildi; `Back` tuşunun LFS duraklatma menüsünü açması engellendi ve Hızlı Menü / `InputDrain` / tuş göstergesi DirectInput yalıtımı düzeltildi.
  - Sol sinyal (`/press 7`), sağ sinyal (`/press 8`) ve dörtlüler (`/press 9`) tekrar basıldığında `/press 0` ile kapanacak şekilde aç-kapa (`IndicatorToggleTracker` + canlı `IS_AII ShowLights` senkronu) yapıldı ve alttaki sürüş kısayolu bildirim şeridi kaldırıldı.

### English
- **Driving & feel package (`src/car_specs.hpp`, `src/steering_help.hpp`, `src/rumble.hpp`, `src/controller_axes.hpp`, `src/hud.cpp`):**
  - Added **Drift** steering assist mode, real wheelbase (`carWheelbase`) Ackermann scaling across 20 official LFS cars, and an independent steering deadzone (`SteeringDeadzonePercent`).
  - Added front brake lockup (**ABS**, ~18 Hz pulse) rumble, selectable `RumbleMode` (`Balanced` / `Grip & Brake` / `Full`), and motor floor deadband (`rumbleMotorFloor`).
  - Added automatic per-car profile switching (`AutoCarProfile`, `[CarProfiles]` INI section) and a live driving telemetry HUD (`InputMonitor`: `Off / Input / Telemetry / Both`).
- **Resilience, AoB scanner & pure C# installer (`tools/setup/LfsPadInstaller.cs`, `tools/setup/LfsPadSetup.cs`, `src/lfs_scanner.hpp`, `src/menu_nav.cpp`, `src/settings_ui.cpp`):**
  - Replaced `powershell.exe` setup/repair execution with a zero-dependency pure C# installer engine (`LfsPadInstaller`) and added a **Diagnose / Repair…** dialog in `LfsPadSetup.exe`.
  - Added a PE32 `.text` AoB fallback scanner (`discoverLfsProfileFromImage`, `"auto (AoB)"`) resolving all 22 core Options/menu RVAs on unknown LFS builds, an unsaved-settings guard (`Save & leave / Discard / Stay`), and native menu table/label caching in `src/menu_nav.cpp`.
- **Driving shortcut & DirectInput fixes (`src/platform.cpp`, `src/controller_axes.hpp`, `src/driving_shortcuts.hpp`, `src/rumble.hpp`, `src/hud.cpp`, `src/runtime.cpp`):**
  - Fixed DirectInput `DIDFT_ANYINSTANCE` (`c_dfDIJoystick2`) button-index resolution so `Back` no longer leaks into LFS's native pause menu and Quick Menu / `InputDrain` / Input Monitor button filtering works accurately.
  - Made Left Indicator, Right Indicator, and Hazard Lights driving shortcuts toggle ON/OFF cleanly on repeat presses (`IndicatorToggleTracker` synced via `IS_AII ShowLights`), and removed the bottom driving-shortcut toast banner.

---

## [v0.9.0] — 2026-12-07

### Türkçe
- **Direksiyon yardımı fizik ve araç değişimi düzeltmeleri (`src/steering_help.hpp`, `src/controller_axes.hpp`, `src/insim.cpp`, `src/runtime.hpp`, `src/runtime.cpp`):**
  - `targetWheelAngle()` içinde `observedLatAccel` ile çift sayılan `aeroGripFactor * v²` eklemesi kaldırıldı; kübik direksiyon kutusunda (*Turn Compensation*) karşı direksiyon `solveCubicSteeringAxis()` ile ölçeklendi ve `steeringRequest()` bit paketleme öncesi alan taşmaları sınırlandı.
  - `SimState::localPlayerGeneration` ve garaj (`mode == 3`) geçiş kontrolüyle araç/kurulum değiştiğinde öğrenilen direksiyon durumu otomatik sıfırlanıyor.
- **Pencere yaşam döngüsü ve iş parçacığı güvenliği (`src/native_options.hpp`, `src/native_options.cpp`, `src/menu_nav.cpp`, `src/runtime.cpp`, `src/runtime_state.hpp`):**
  - `WM_CLOSE` geldiğinde `exitFlag` destekli sürümlerde açık **Seçenekler → LfsPad** sayfası artık erken kapatılmıyor (çıkış onayı iptal edilirse ayarlar korunuyor); kapanışta `nativeOptions::uninstall()` ile `.text` bellek yamaları orijinaline döndürülüyor.
  - `WM_ACTIVATEAPP` odaktan çıkma yolu için `mouseDown`/`cursorDragging`/`viewerDrag`/`colourDragging` atomikleştirildi, `pendingKeys` `pendingKeysMutex` ile korundu ve `cancelFinishHold()` çağrısı render iş parçacığına devredildi.
- **Yerel WinHTTP güncelleme denetimi (`src/update_check.hpp`, `src/updater.cpp`, `CMakeLists.txt`, `tools/update.ps1`):**
  - Oyun açılışındaki ve ayarlardaki güncelleme denetimi PowerShell alt süreci yerine doğrudan C++ içinde TLS 1.2/1.3 destekli **WinHTTP** + katı RFC-8259 JSON ayrıştırıcı (`evaluateGitHubReleasesJson`) üzerinden çalışacak şekilde yenilendi (`?per_page=100`).
- **Tek kaynaktan LFS sürüm listesi ve kurulum/derleme düzeltmeleri (`tools/sync-builds.ps1`, `tools/build.ps1`, `tools/build-setup.ps1`, `tools/package.ps1`, `tools/setup/LfsPadSetup.cs`, `src/hud.cpp`):**
  - Desteklenen LFS SHA-256 listesi yalnızca `src/lfs_profile.hpp` dosyasından okunup kurulum sihirbazına üretiliyor ve paketlemede doğrulanıyor; `LfsPadSetup` doğrulanmamış sürümde **Kur** düğmesini devre dışı bırakıyor ve lisans penceresi fontlarını temizliyor.
  - `tools/build.ps1` içine `zig-ar.cmd` ve `zig-ranlib.cmd` eklendi; `drawCornerHints()` dizi sınır koruması eklendi ve `Quick action` / `Overlay menu cursor` logları `Diagnostics=1` altına alındı.
- **Mimari sadeleştirme (`src/runtime.cpp`, `CMakeLists.txt`, `docs/assets/settings-preview.svg`, `README.md`, `README.en.md`):**
  - `frame()` fonksiyonu odaklı yardımcı işlevlere bölündü, eklenti modülü denetimi önbelleklendi ve geliştirici `Ctrl+Shift+*` sentetik giriş kancaları `LFSPAD_DEV_DIAGNOSTICS` (varsayılan `OFF`) CMake seçeneği arkasına alındı.

### English
- **Steering assist physics & vehicle-switch fixes (`src/steering_help.hpp`, `src/controller_axes.hpp`, `src/insim.cpp`, `src/runtime.hpp`, `src/runtime.cpp`):**
  - Removed phantom `aeroGripFactor * v²` double-counting in `targetWheelAngle()`, inverted countersteer corrections through the learned cubic steering rack (`solveCubicSteeringAxis()`), clamped `steeringRequest()` bit-fields before packing, and reset learned steering assist state on car/garage transitions (`SimState::localPlayerGeneration` + `mode == 3`).
- **Window lifecycle & thread safety (`src/native_options.hpp`, `src/native_options.cpp`, `src/menu_nav.cpp`, `src/runtime.cpp`, `src/runtime_state.hpp`):**
  - Preserved open **Options → LfsPad** state when LFS's `WM_CLOSE` confirmation is cancelled on `exitFlag`-capable builds, restored `.text` operands cleanly in `nativeOptions::uninstall()`, made drag state atomics thread-safe across `WM_ACTIVATEAPP`, synchronized `pendingKeys` with `pendingKeysMutex`, and deferred `cancelFinishHold()` to the render thread.
- **Native WinHTTP in-game update checking (`src/update_check.hpp`, `src/updater.cpp`, `CMakeLists.txt`, `tools/update.ps1`):**
  - Replaced the launch/manual update-check `powershell.exe` subprocess with a native **WinHTTP** TLS 1.2/1.3 check thread and strict RFC-8259 JSON parser (`evaluateGitHubReleasesJson`), querying `?per_page=100` directly in C++.
- **Single-source LFS build sync, installer & build fixes (`tools/sync-builds.ps1`, `tools/build.ps1`, `tools/build-setup.ps1`, `tools/package.ps1`, `tools/setup/LfsPadSetup.cs`, `src/hud.cpp`):**
  - Generated and verified supported LFS SHA-256 builds from `src/lfs_profile.hpp` for `LfsPadSetup.exe` and `package.ps1`; disabled Install/Update on unverified executables in `LfsPadSetup.cs` while keeping Uninstall available; fixed `CMAKE_AR`/`CMAKE_RANLIB` (`zig-ar.cmd`/`zig-ranlib.cmd`) in `tools/build.ps1`; added `drawCornerHints()` bounds guards and diagnostic log gating.
- **Architecture cleanup (`src/runtime.cpp`, `CMakeLists.txt`, `docs/assets/settings-preview.svg`, `README.md`, `README.en.md`):**
  - Split `frame()` into single-purpose helpers, cached overlay module probing, gated developer `Ctrl+Shift+*` synthetic input hooks behind `LFSPAD_DEV_DIAGNOSTICS` (`OFF` by default), and updated preview captions.

---

## [v0.8.2] — 2026-12-05

### Türkçe
- **Matematiksel kübik hıza duyarlı direksiyon yardımı (`src/steering_help.hpp`, `src/controller_axes.hpp`, `src/rumble.hpp`, `src/runtime.cpp`):** LFS'nin **Turn Compensation** kübik direksiyon eğrisini (`|δ(u)| = a|u| + b|u|³`) canlı 2×2 düzenlileştirilmiş RLS kestirimi ile öğrenme, Newton-Raphson kübik eksen terslemesi, kararlı durum kapısı (`|u - prev| <= 0.04`), `OutSimInputs::InputSteer` direksiyon açısı tercihi ve `rackA / (rackA + rackB)` yumuşatma ölçeklemesi eklendi; **Dengeli** ve **Güçlü** modlarında yüksek hızlı viraj dönüşleri doğru hale getirildi.
- **DirectInput kontrolcü yenileme (`yenile` / `SHIFT+C`) çökme düzeltmesi (`src/core.hpp`, `src/platform.cpp`):** Başka bir modül/eklenti (harici yükleyici vb.) `IDirectInputDevice8` vtable yuvalarını (`GetDeviceState` / `GetDeviceData`) sardıktan sonra `yenile`ye basıldığında `createHook` ve `inputHook` işlevlerinin kayıtlı orijinal işaretçileri `LfsPad`'in kendi kancalarıyla ezmesini (`formatHook` sonsuz özyineleme / yığın taşması) önleyen `hookVtableSlot()` eklendi; tüm DirectInput kancalarındaki kontrolsüz `.at(...)` erişimleri güvenli `.find(...)` + null/self korumalarıyla değiştirildi.

### English
- **Mathematical cubic speed-sensitive steering assist (`src/steering_help.hpp`, `src/controller_axes.hpp`, `src/rumble.hpp`, `src/runtime.cpp`):** Added live 2×2 regularized RLS cubic rack identification (`|δ(u)| = a|u| + b|u|³` matching LFS's Turn Compensation), Newton-Raphson cubic axis inversion, steady-state gating, `OutSimInputs::InputSteer` angle preference, and `rackA / (rackA + rackB)` softening scaling so Balanced and Strong modes deliver accurate high-speed cornering.
- **DirectInput controller refresh (`Refresh` / `SHIFT+C`) crash fix (`src/core.hpp`, `src/platform.cpp`):** Added `hookVtableSlot()` so external hooks wrapping `IDirectInputDevice8` slots (`GetDeviceState`/`GetDeviceData`) no longer cause `createHook` or `inputHook` to overwrite saved originals with `LfsPad`'s own hooks (fixing infinite `formatHook` recursion / stack overflow), and replaced unchecked `.at(...)` lookups with safe `.find(...)` + null/self guards.

---

## [v0.8.1] — 2026-12-05

### Türkçe
- **LFS 0.8C43 (32-bit) tam desteği (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `tools/setup/LfsPadSetup.cs`):** `0.8C38`–`0.8C41` yanında **Live for Speed 0.8C43** (`E5E85A95B9B735AF45A8CDDAB4273C9CDCA4868D47C1A17952362BC65D0D5EAC`) için doğrulanmış tüm 49 RVA eklendi; yerel **Seçenekler → LfsPad**, menü kısayolları, garaj, listeler ve otomatik debriyaj desteği bu yeni oyun sürümünde tam çalışacak şekilde güncellendi.

### English
- **Full LFS 0.8C43 (32-bit) support (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `tools/setup/LfsPadSetup.cs`):** Added a verified full 49-RVA profile for **Live for Speed 0.8C43** (`E5E85A95B9B735AF45A8CDDAB4273C9CDCA4868D47C1A17952362BC65D0D5EAC`) alongside `0.8C38`–`0.8C41` (native `Options → LfsPad`, menu navigation, garage, lists, and auto-clutch).

---

## [v0.8.0] — 2026-12-01

### Türkçe
- **Modern Kurulum Sihirbazı (`tools/setup/LfsPadSetup.cs`, `lfspad.ico`, `LfsPadSetup.manifest`):** Eski basit form yerine klasik InstallShield / Windows 11 tarzında iki panelli yeni kurulum sihirbazı tasarlandı:
  - Koyu motorsport sol yan panel, LfsPad amblemi, sürüm rozeti ve 4 adımlı canlı ilerleme göstergesi.
  - Yüksek DPI (`PerMonitorV2`) bildirimi ve çok boyutlu özel `lfspad.ico` uygulama simgesi.
  - Modern Windows klasör seçici (`IFileOpenDialog`), seçilen `LFS.exe` sürümünü (`0.8C38`–`0.8C41`) hash ile doğrulayan canlı durum kartı, özel yuvarlatılmış düğmeler ve akıcı ilerleme çubuğu.

### English
- **Modern Setup Wizard (`tools/setup/LfsPadSetup.cs`, `lfspad.ico`, `LfsPadSetup.manifest`):** Replaced the legacy basic dialog with a clean two-pane InstallShield / Windows 11-style setup wizard:
  - Dark motorsport left sidebar featuring the LfsPad emblem, version pill, and 4-step progress tracker.
  - High-DPI (`PerMonitorV2`) Win32 manifest and custom multi-size `lfspad.ico` application icon.
  - Native Windows `IFileOpenDialog` folder picker, live SHA-256 build verification card (`0.8C38`–`0.8C41`), custom rounded buttons, and smooth progress indicator.

---

## [v0.7.0] — 2026-12-01

### Türkçe
- **LFS 0.8C41 (32-bit) tam desteği (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `tools/setup/LfsPadSetup.cs`):** `0.8C38`, `0.8C39` ve `0.8C40` yanında **Live for Speed 0.8C41** (`B592128078E33D30D3971EE1FA81A4BC613229312F1267D1096942A8E749923E`) için doğrulanmış tam RVA profili eklendi; yerel **Seçenekler → LfsPad**, menü, garaj, liste ve otomatik debriyaj özellikleri güncellendi.
- **Kararlılık, iş parçacığı ve kaynak güvenliği:**
  - `runtime.cpp`: Windows yazı tipi klasörü dinamik (`GetWindowsDirectoryA` + `arial.ttf` yedeği) çözüldü; ImGui glif aralığı Türkçe/Avrupa/ok simgelerini kapsayacak şekilde genişletildi; `overlayTargets`/`overlayShield` çift tamponlandı; `renderMutex` ve `WM_DESTROY`/`WM_NCDESTROY` kapatma (`shutdownRuntime()`) eklendi; gereksiz tıklama/kısayol günlükleri `Diagnostics=1` altına alındı.
  - `platform.cpp`: `logMutex` ve 512 KB `LfsPad.previous.log` döndürme eklendi; `CreateDXGIFactory2` kanca desteği eklendi.
  - `rumble.cpp`, `insim.cpp`, `native_options.cpp`: Boşta sıfır CPU tüketen titreşim watchdog zamanlayıcısı (`shutdownMotors()`), tekilleştirilmiş InSim başlatma günlüğü ve atomik `openRequested` eklendi.
- **Arayüz, kurulum ve yedek temizliği:** Sağ sütundaki yinelenen `"Güncelleme denetle"` düğmesi kaldırıldı; `QuickMenu=Off` + `Yalnızca kısayol` çakışma uyarısı eklendi; `LfsPad.ini` içine `DrivingShortcutsMode` ve `DrivingShortcuts` varsayılanları belgelendi; eski `update-*`/`worker-*` yedek klasörleri otomatik budanıyor (orijinal + en yeni 3 korunuyor) ve kaldırmada `addons\LfsPad\update\*` temizleniyor; kullanıcı ZIP paketinden `VALIDATION.md` çıkarıldı.
- **Kod modülerleştirmesi:** Monolitik `src/runtime.cpp` dosyası 7 odaklı modüle bölündü (`runtime_state.hpp`, `config.cpp`, `updater.cpp`, `menu_nav.cpp`, `hud.cpp`, `keyboard.cpp`, `settings_ui.cpp`) ve `CMakeLists.txt` / `ARCHITECTURE.md` güncellendi.

### English
- **Full LFS 0.8C41 (32-bit) support (`src/lfs_profile.hpp`, `tools/install-common.ps1`, `tools/setup/LfsPadSetup.cs`):** Added a verified full RVA profile for **Live for Speed 0.8C41** (`B592128078E33D30D3971EE1FA81A4BC613229312F1267D1096942A8E749923E`) alongside `0.8C38`, `0.8C39`, and `0.8C40`.
- **Stability, thread & resource safety:** Dynamic Windows Fonts path (`GetWindowsDirectoryA` + `arial.ttf` fallback), expanded ImGui glyph ranges, double-buffered overlay state, `renderMutex` + full D3D11/ImGui shutdown cleanup, thread-safe `log()` with 512 KB `LfsPad.previous.log` rotation, `CreateDXGIFactory2` hook support, zero-CPU idle rumble watchdog timer, deduplicated InSim init logs, diagnostic-gated click/shortcut logging, and atomic `openRequested`.
- **UX & backup hygiene:** Removed duplicate right-column "Check updates" button, added `QuickMenu=Off` + `ChordOnly` conflict warnings, documented `DrivingShortcutsMode`/`DrivingShortcuts` in `LfsPad.ini`, pruned old `update-*`/`worker-*` backup directories (keeping original + newest 3), cleaned `addons\LfsPad\update\*` on uninstall, and excluded `VALIDATION.md` from end-user binary ZIPs.
- **Code modularization:** Split monolithic `src/runtime.cpp` into 7 focused modules (`runtime_state.hpp`, `config.cpp`, `updater.cpp`, `menu_nav.cpp`, `hud.cpp`, `keyboard.cpp`, `settings_ui.cpp`).

---

## [v0.6.1] — 2026-11-30

### Türkçe
- **Oyun içi otomatik güncelleme kapanma düzeltmesi (`native_options.cpp`, `lfs_profile.hpp`, `runtime.cpp`):** `Seçenekler → LfsPad` açıkken `/exit` veya `WM_CLOSE` geldiğinde özel ayar sayfasının açık kalıp LFS'nin kapanmasını engellemesi (`LFS did not close within 45 seconds`) giderildi; `drawPage()` artık LFS çıkış bayrağını (`0.8C38`: `0x49ce38`, `0.8C40`: `0x49de2c`) ve kapanma isteğini izleyip alt pencereyi temizce kapatıyor.
- **Kapanma ve yeniden başlatma dayanıklılığı (`runtime.cpp`, `tools/update.ps1`):** InSim `/exit` komutu 3 saniye içinde kapanmayı tamamlamazsa veya InSim geçici olarak kapalıysa `WM_CLOSE` yedeği eklendi; `update.ps1` kurulumdan önce `$game.Handle` tutamacını bırakıp `dxgi.dll` kilidinin açılmasını bekliyor. Pistten manuel güncelleme denetiminde yeni sürüm bildirimi ve ana menü yönlendirmesi düzeltildi.
- **4 basamaklı sürüm desteği (`core.hpp`, `update.ps1`, `package.ps1`, `build-setup.ps1`):** `X.Y.Z.W` gibi geriye dönük dört parçalı sürümler tüm sürüm denetimi, paketleme ve kurulum araçlarında desteklendi.

### English
- **In-game auto-updater exit fix (`native_options.cpp`, `lfs_profile.hpp`, `runtime.cpp`):** Fixed LFS stalling for 45 seconds (`LFS did not close within 45 seconds`) when `/exit` or `WM_CLOSE` ran while **Options → LfsPad** was open; `drawPage()` now checks LFS's exit flag (`0.8C38`: `0x49ce38`, `0.8C40`: `0x49de2c`) and close requests so the child modal unwinds cleanly.
- **Exit fallback & post-exit settle (`runtime.cpp`, `tools/update.ps1`):** Added a `WM_CLOSE` fallback if InSim is unavailable or `/exit` does not close the window within 3 seconds, disposed the LFS process handle and waited for `dxgi.dll` lock release before running `install.ps1`, and fixed manual update notices while on track.
- **4-part version support (`core.hpp`, `update.ps1`, `package.ps1`, `build-setup.ps1`):** Added `X.Y.Z.W` version parsing, comparison, packaging, and setup assembly support (backward-compatible `X.Y.Z.W` parser).

---

## [v0.6.0] — 2026-11-30

### Türkçe
- **Tüm 38 LFS klavye sürüş kısayolu gamepad'e eklendi (`driving_shortcuts.hpp`):** Pistte **doğrudan D-pad** (`←/→` sol/sağ sinyal, `↓` dörtlüler, `↑` farlar), **kısayol + D-pad** (`Back + ↑/↓/←/→`: far modu döngüsü, uzun far, ön/arka sis) ve `Back` basılı tutulunca açılan **4 sekmeli Hızlı İşlem Merkezi** (`LB/RB`: *Hızlı*, *Işıklar*, *Görüş / HUD*, *Yarış* — `F9–F12`, ayna, yarış hattı, sürücü adları, HUD gizleme, pit/tekrar/oylama vb.).
- **Sürüş kısayolları ayarları ve profiller:** **SÜRÜŞ → Sürüş kısayolları** (`D-pad + kısayol` / `Yalnızca kısayol` / `Kapalı`) ve sağ sütunda 8 özelleştirilebilir D-pad/kısayol yuvası içeren yeni yerel alt görünüm eklendi; ayarlar her oyuncu profilinde ayrı saklanır.

### English
- **All 38 LFS keyboard driving shortcuts on gamepad (`driving_shortcuts.hpp`):** Added on-track **direct D-pad** (`←/→` left/right indicators, `↓` hazards, `↑` headlights), **quick-button + D-pad chord** (`Back + ↑/↓/←/→`: cycle headlights, high/low beam, front/rear fog), and a **4-tab Quick Menu hub** (`LB/RB`: *Quick*, *Lights*, *View / HUD*, *Race* covering `F9–F12`, mirrors, racing line, driver names, HUD toggle, pit/replay/race actions).
- **Driving shortcuts settings view & profiles:** Added **DRIVING → Driving shortcuts** mode and an 8-slot customization sub-view stored per player profile.

---

## [v0.5.0] — 2026-11-30

### Türkçe
- **Üç sütunlu yerel ayarlar menüsü:** `Seçenekler → LfsPad` (ve `LT + RT`) sayfası sarı-limon bölüm başlıkları (**GENEL**, **SÜRÜŞ**, **KISAYOLLAR VE SÜRÜM**), etiket sütunu, buzlu değer hapları, yerel sürüklenebilir kaydırıcılar (`◀` / `▶`) ve sağ tarafta durum bilgisi + **AYARLAR** eylem sütunu ile yeniden tasarlandı.
- **Tuş atamaları alt görünümü:** Dokuz menü tuş ataması doğrudan tuş yakalama (**A** / **X** / **Ata**), `<`/`>` ile seçim ve **Varsayılanlara dön** seçenekleriyle ayrı görünüme taşındı.
- **İki sütunlu kontrolcü gezinmesi:** `LB/RB` ile sol ayarlar ve sağ eylem sütunu arasında geçiş (`SettingsNavigation`).

### English
- **Redesigned native 3-column Settings menu:** Rebuilt `Options → LfsPad` (and `LT + RT`) with lime-yellow section headers (**GENERAL**, **DRIVING**, **SHORTCUTS & VERSION**), aligned labels, frosted pills, native draggable sliders (`◀` / `▶`), and a right-hand status + **SETTINGS** action column.
- **Dedicated Button bindings sub-view:** All nine menu bindings moved to a clean sub-view with direct button capture (**A** / **X** / **Assign**), `<`/`>` cycling, and **Reset defaults**.
- **Two-column controller navigation:** Switch cleanly between left setting rows and the right action panel with `LB/RB`.

---

## [v0.4.3] — 2026-11-30 (Pre-release)
- **TR:** **Live for Speed 0.8C40 (32-bit)** tam RVA profili eklendi (`0.8C38` ve `0.8C39` desteği korunarak).
- **EN:** Added full verified RVA profile for **Live for Speed 0.8C40 (32-bit)** alongside `0.8C38` and `0.8C39`.

## [v0.4.2] — 2026-11-24 (Pre-release)
- **TR:** Merkezi `src/lfs_profile.hpp` sürüm profili yapısı ve **LFS 0.8C39 (32-bit)** tam desteği eklendi; tanınmayan LFS sürümlerinde sürüş özellikleri, R3/eklenti imleci ve klavye açık kalacak şekilde güvenli geri dönüş modu eklendi.
- **EN:** Introduced centralized `src/lfs_profile.hpp` build profiles with full **LFS 0.8C39 (32-bit)** support and safe fallback behavior on unrecognized builds.

## [v0.4.1] — 2026-11-23 (Pre-release)
- **TR:** LfsPad ayarları LFS'nin **Seçenekler → LfsPad** sayfası içine yerel olarak gömüldü; menüden çıkarken basılı tutulan girdilerin serbest bırakılması iyileştirildi.
- **EN:** Embedded LfsPad settings directly inside LFS's **Options → LfsPad** page and refined held-input drain when leaving menus.

## [v0.4.0] — 2026-11-23 (Pre-release)
- **TR:** Oyun içi güncelleyiciye GitHub ön sürüm kontrolü ve kurulum onayı, Modlar ekranında otomatik klavye açılışı eklendi.
- **EN:** Added in-game updater approval/pre-release support and automatic on-screen keyboard opening in the Mods search/author fields.

## [v0.3.0] — 2026-11-23 (Pre-release)
- **TR:** Hıza ve lastik kaymasına bağlı **Direksiyon yardımı** (*Dengeli* / *Güçlü*), direksiyon eğrileri (*Doğrusal* / *Yumuşak* / *Çok yumuşak*), **Otomatik debriyaj** kısayolu, üç oyuncu profili ve adım adım **Kontrolcümü test et** aracı eklendi.
- **EN:** Added speed- and slip-aware **Steering assist** (*Balanced* / *Strong*), steering response curves, **Auto clutch** shortcut, three player profiles, and the guided **Test controller** diagnostic screen.

## [v0.2.0] — 2026-11-21 (Pre-release)
- **TR:** diğer `dinput8.dll` eklentileriyle uyumlu çalışacak `dxgi.dll` yükleme zincirine geçildi, eklenti imleci (`LB + RB`), sekmeli ayarlar ve oyun içi GitHub sürüm kontrolü eklendi.
- **EN:** Migrated loader to `dxgi.dll` for DirectInput plugin coexistence; added external overlay pointer (`LB + RB`), tabbed settings, and GitHub release checks.

## [v0.1.0 – v0.1.6] — 2026-11-21 (Pre-release)
- **TR:** İlk sürümler — XInput ve SDL3 gamepad gezinmesi, Türkçe Q / English QWERTY ekran klavyesi, ayrı `LT`/`RT` tetik kaydırıcıları, OutSim/InSim sürüş titreşimi, canlı giriş göstergesi ve yerel kurulum/kaldırma EXE'si.
- **EN:** Initial releases — XInput & SDL3 menu navigation, Turkish Q / English QWERTY on-screen keyboard, separate `LT`/`RT` trigger sliders, OutSim/InSim driving vibration, live input display, and setup/uninstall EXE.

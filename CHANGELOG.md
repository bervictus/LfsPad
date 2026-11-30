# Changelog · Sürüm Geçmişi

**Türkçe / English** · [Ana Sayfa (TR)](README.md) · [Home (EN)](README.en.md)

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
- **RFS tarzı üç sütunlu yerel ayarlar menüsü:** `Seçenekler → LfsPad` (ve `LT + RT`) sayfası sarı-limon bölüm başlıkları (**GENEL**, **SÜRÜŞ**, **KISAYOLLAR VE SÜRÜM**), etiket sütunu, buzlu değer hapları, yerel sürüklenebilir kaydırıcılar (`◀` / `▶`) ve sağ tarafta durum bilgisi + **AYARLAR** eylem sütunu ile yeniden tasarlandı.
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
- **TR:** Merkezi `src/lfs_profile.hpp` sürüm profili yapısı ve **LFS 0.8C39 (32-bit)** tam desteği eklendi; tanınmayan LFS sürümlerinde sürüş özellikleri, R3/RFS imleci ve klavye açık kalacak şekilde güvenli geri dönüş modu eklendi.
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
- **TR:** RFS ile birlikte kararlı çalışacak `dxgi.dll` yükleme zincirine geçildi, RFS imleci (`LB + RB`), sekmeli ayarlar ve oyun içi GitHub sürüm kontrolü eklendi.
- **EN:** Migrated loader to `dxgi.dll` for RFS coexistence; added RFS pointer (`LB + RB`), tabbed settings, and GitHub release checks.

## [v0.1.0 – v0.1.6] — 2026-11-21 (Pre-release)
- **TR:** İlk sürümler — XInput ve SDL3 gamepad gezinmesi, Türkçe Q / English QWERTY ekran klavyesi, ayrı `LT`/`RT` tetik kaydırıcıları, OutSim/InSim sürüş titreşimi, canlı giriş göstergesi ve yerel kurulum/kaldırma EXE'si.
- **EN:** Initial releases — XInput & SDL3 menu navigation, Turkish Q / English QWERTY on-screen keyboard, separate `LT`/`RT` trigger sliders, OutSim/InSim driving vibration, live input display, and setup/uninstall EXE.

<div align="center">

<img src="docs/assets/banner.svg?v=1.0.5.1" alt="LfsPad - Native gamepad support for Live for Speed" width="100%" />

**English** · [Türkçe](#türkçe) · [Controls (EN)](CONTROLS.md) · [Kontroller (TR)](KONTROLLER.md)

<p>
  <a href="https://github.com/bervictus/LfsPad/releases/latest">
    <img src="https://img.shields.io/github/v/release/bervictus/LfsPad?label=Release&color=41FFC4&labelColor=0D1520" alt="Latest Release" />
  </a>
  <a href="https://github.com/bervictus/LfsPad/releases">
    <img src="https://img.shields.io/github/downloads/bervictus/LfsPad/total?label=Downloads&color=DAFF57&labelColor=0D1520" alt="Downloads" />
  </a>
  <a href="https://github.com/bervictus/LfsPad/actions/workflows/ci.yml">
    <img src="https://github.com/bervictus/LfsPad/actions/workflows/ci.yml/badge.svg" alt="CI" />
  </a>
  <img src="https://img.shields.io/badge/LFS-0.8C38%E2%80%930.8D-D26220?labelColor=0D1520" alt="LFS 0.8C38-0.8D" />
  <a href="LICENSE">
    <img src="https://img.shields.io/github/license/bervictus/LfsPad?label=License&color=68A8FF&labelColor=0D1520" alt="MIT License" />
  </a>
</p>

</div>

# LfsPad

LfsPad adds console-style controller support to **Live for Speed** (`0.8C38`–`0.8C45` + `0.8D`), covering every menu, the garage, Mods/Servers browsers, text input, and on-track driving. It loads directly with the game via `dxgi.dll`, adds a native **Options → LfsPad** settings page inside LFS, and automatically steps out of the way whenever you touch your mouse or keyboard.

---

## Screenshots

<div align="center">
  <img src="docs/assets/screenshot-settings.png" alt="LfsPad Options screen inside Live for Speed 0.8C43" width="96%" />
  <br />
  <sub><em>Native <strong>Options → LfsPad</strong> page running inside LFS 0.8C43.</em></sub>
  <br /><br />
  <img src="docs/assets/screenshot-driving-feel.png" alt="Pedals and haptics subpage" width="48%" />
  <img src="docs/assets/screenshot-keyboard.png" alt="Built-in Turkish Q / English QWERTY on-screen keyboard" width="48%" />
  <br />
  <sub><em><strong>Pedals &amp; haptics</strong> (curves, Soft-ABS, triggers, LED, gyro) and the built-in <strong>on-screen keyboard</strong>.</em></sub>
</div>

---

## What It Does

- **Full Menu & Garage Navigation:** Browse main screens, replays, multiplayer servers, the Mods grid, setups, car colours, and the 3D viewer with D-pad or left stick. Jump long lists with `LT` / `RT`, or tilt the right stick anytime for an instant precision cursor (`R3` locks/toggles).
- **Automatic Mouse/Keyboard ↔ Gamepad Handoff:** Moving the mouse or typing on a real keyboard immediately hides the gamepad focus box, cursor ring, corner hints, and auto keyboard without disturbing driving. Touching the pad picks focus back up from whichever button you are pointing at.
- **On-Screen Virtual Keyboard Everywhere:** Pops up automatically across all LFS text fields — standard modal dialogs, in-game chat (`T`), **Search / Author** in Mods, and **Search** in Multiplayer Servers (docking above bottom-edge boxes so it never covers what you type). Includes English QWERTY and Turkish Q layouts.
- **Steering & Pedal Feel:** Speed-sensitive steering assist (*Balanced*, *Strong*, *Drift*) scaled to each car's wheelbase while keeping full parking lock, *Soft* / *Extra soft* steering curves, independent steering and trigger deadzones, throttle/brake response curves, optional **Soft-ABS** brake lockup assist, one-click *Road / Formula / Drift / Raw* presets, and optional USB gyro steering.
- **Rumble, Trigger Haptics & RGB LED:** Engine, shift, tyre slip, lockup, and impact rumble via OutSim + InSim, plus **Xbox Impulse Triggers** (`Windows.Gaming.Input`) and **USB DualSense** adaptive trigger resistance + shift/pit/ABS lightbar LED.
- **50 On-Track Shortcuts & Quick Hub:** Direct D-pad indicators and headlights, 8 customizable chord shortcuts, and a 5-tab sticky Quick Hub (`Back + LB/RB`) with `2x` confirmation on race-ending actions and live light indicators.
- **Safe Loader & Verified Updater:** Loads cleanly via `dxgi.dll` without interfering with `dinput8.dll` plugins, includes an AoB scanner fallback for future/unlisted LFS builds, and checks GitHub releases over HTTPS with SHA-256 verification.

---

## Installation

1. **Close LFS**, then download `LfsPad-1.0.5.1-setup.exe` from [GitHub Releases](https://github.com/bervictus/LfsPad/releases/latest) and run it.
2. Pick **EN** or **TR** in the top-right corner if needed, and confirm your LFS folder (the one containing `LFS.exe`).
3. Click **Install** (or **Update** if upgrading) and launch LFS. Your bindings, profiles, and `LfsPad.ini` are preserved, and `OutSim` in `cfg.txt` is enabled automatically if off.

> [!NOTE]
> **Windows SmartScreen:** Since LfsPad is an open-source release without a commercial code-signing certificate, Windows SmartScreen may show a prompt on first launch. Click **More info → Run anyway** (you can compare the `.exe` SHA-256 checksum on the release page first). LfsPad only uses local controller hooks and official InSim/OutSim telemetry.

<details>
<summary><strong>Separate Throttle (RT) and Brake (LT) axis setup</strong></summary>

1. In LFS **Options → Controls**, set throttle and brake axes to **separate**.
2. Open **Axes / FF**, assign throttle to **Slider 0** (`RT`) and brake to **Slider 1** (`LT`), and set both directions to normal.
3. Pull both triggers together and confirm both bars move independently.

</details>

<details>
<summary><strong>Manual ZIP install, uninstall, and remote InSim</strong></summary>

With LFS closed, extract `LfsPad-<version>-win32.zip` and run PowerShell inside the extracted folder:

```powershell
# Install
./tools/install.ps1 -GameDirectory 'C:\LFS'

# Update
./tools/install.ps1 -GameDirectory 'C:\LFS' -Update

# Uninstall (preserves LfsPad.ini and existing plugins)
./tools/uninstall.ps1 -GameDirectory 'C:\LFS'
```

By default LfsPad binds to `127.0.0.1` on the InSim port in your startup script. To allow another InSim client on your LAN, add `AllowRemoteInSim=1` under `[General]` in `LfsPad.ini` and restart LFS.

</details>

<details>
<summary><strong>Build from source (Windows, CMake + Ninja)</strong></summary>

```powershell
./tools/build.ps1
./tools/build-setup.ps1
```

Build outputs and the setup `.exe` are written to `artifacts/`.

</details>

---

## Supported Builds & Controllers

| LFS Build | Status | Notes |
|---|---|---|
| **0.8C38 – 0.8C41, 0.8C43, 0.8C45, 0.8D** | Full support | Verified offsets for menus, garage, lists, native Options, and auto-clutch |
| **Other / newer builds** | AoB fallback | Signature scan locates native Options; safely disables hooks if unmatched while driving & pointer stay active |

| Controller | Notes |
|---|---|
| **Xbox One / Series / 360 & XInput** | Plug & play over USB or wireless. Impulse Triggers work on Xbox One / Series over WGI. |
| **DualSense / DualShock 4** | Supported over USB and Bluetooth; USB is required for adaptive triggers, RGB LED, rumble, and gyro. |
| **Other SDL3 / DirectInput pads** | Supported via SDL3 / XInput mapping; PS3 Sony `sixaxis.sys` and USB adapters covered in [CONTROLS.md](CONTROLS.md). |

---

## Default Controls

| Action | Default | PlayStation |
|---|---|---|
| Navigate / Move focus | `D-pad` or `Left Stick` | `D-pad` or `Left Stick` |
| Select / Back | `A` / `B` | `Cross` / `Circle` |
| Switch tabs / List pages | `LB` / `RB` · Fast paging `LT` / `RT` | `L1` / `R1` · `L2` / `R2` |
| Pause / Race menu | `Start` | `Options` |
| Open LfsPad settings | Hold `LT + RT` in menu | Hold `L2 + R2` |
| Screen shortcuts | `Back + D-pad` | `Share/Create + D-pad` |
| Pointer mode | Tilt `Right Stick` (instant) or `R3` (lock) | `Right Stick` / `R3` |
| On-screen keyboard | `Y` (auto-opens on text fields) | `Triangle` |
| On-track signals & lights | `D-pad` (`←/→` signals, `↓` hazards, `↑` lights) | `D-pad` |
| 50 LFS shortcuts Quick Hub | Hold `Back` + `D-pad` / `LB/RB` | `Share/Create` + `D-pad` / `L1/R1` |

See **[CONTROLS.md](CONTROLS.md)** for profiles, custom bindings, telemetry HUD, steering assist tuning, and replay controls.

## Documentation

[CONTROLS.md](CONTROLS.md) · [KONTROLLER.md](KONTROLLER.md) · [ARCHITECTURE.md](ARCHITECTURE.md) · [CHANGELOG.md](CHANGELOG.md) · [VALIDATION.md](VALIDATION.md) · [SECURITY.md](SECURITY.md) · [LICENSE](LICENSE)

---

## Türkçe

**LfsPad**, Live for Speed (`0.8C38`–`0.8C45` + `0.8D`) için oyun içi gamepad katmanıdır. Oyunla birlikte `dxgi.dll` üzerinden otomatik yüklenir; oyunun kendi **Seçenekler** menüsüne **LfsPad** sayfasını ekler ve fareye ya da klavyeye dokunduğun anda kendiliğinden geri çekilir.

### Neler Sunuyor?

- **Tam Menü ve Garaj Kontrolü:** Ana menüler, tekrarlar, çok oyunculu sunucular, Modlar ekranı, garaj ayarları/renkler ve 3B araç görüntüleyicide D-pad veya sol analogla gezinebilirsin. Uzun listelerde `LT` / `RT` sayfa atlar; sağ analoğu oynatınca düğme üstünde hassaslaşan imleç anında açılır (`R3` ile sabitlenebilir).
- **Klavye/Fare ↔ Gamepad Otomatik Geçişi:** Menüde fareyi oynattığında veya klavyeden yazdığında yeşil odak çerçevesi, köşe ipuçları, imleç ve otomatik ekran klavyesi anında gizlenir (pistteki sürüş etkilenmez). Kola tekrar bastığında farenin altındaki düğmeden devam edersin.
- **Tüm Yazı Alanlarında Sanal Klavye:** Standart pencereler (sürücü adı, plaka, kurulum kaydetme, şifre), oyun içi sohbet (`T`), Modlar (**Ara / Yazar**) ve Çoklu Oyuncu Sunucular (**Ara**) dahil tüm yazı alanlarında otomatik açılır; ekranın altındaki kutuları kapatmamak için alanın üstüne yerleşir. **Türkçe Q** ve **İngilizce QWERTY** düzenlerini içerir.
- **Direksiyon Yardımı ve Pedal Hissiyatı:** Park manevralarında tam dönüşü korurken aracın dingil mesafesine göre çalışan *Dengeli / Güçlü / Drift* direksiyon yardımı, *Yumuşak / Çok yumuşak* direksiyon eğrileri, menüden ayrı direksiyon ve tetik ölü bölgeleri, gaz/fren eğrileri, **Soft-ABS (fren kilidi desteği)**, tek tık *Yol / Formula / Drift / Ham* şablonları ve USB jiroskop direksiyon desteği sunar.
- **Titreşim, Tetik Geri Bildirimi ve RGB LED:** OutSim/InSim verisiyle motor devri, vites, kayma ve darbe titreşimi verir; **Xbox Impulse Triggers** (`Windows.Gaming.Input`) ve **USB DualSense** adaptif tetik direnci ile devir/pit/ABS LED desteğine sahiptir.
- **50 Sürüş Kısayolu ve Hızlı İşlem Merkezi:** Pistte D-pad üzerinden sinyal ve far kontrolü, `Back + LB/RB` ile kilitlenebilir 5 sekmeli hızlı menüde 50 LFS komutu, kritik komutlarda `2x` onay koruması, 3 oyuncu profili ve araca göre otomatik profil geçişi içerir.
- **Temiz Yükleyici ve Güvenli Güncelleme:** `dxgi.dll` üzerinden yüklendiği için `dinput8.dll` eklentileriyle çakışmaz; listede olmayan yeni LFS sürümleri için imza taraması (AoB) uygular ve güncellemeleri GitHub üzerinden SHA-256 ile doğrular.

### Kurulum

1. **LFS'yi kapat** ve [Son Sürüm sayfasından](https://github.com/bervictus/LfsPad/releases/latest) `LfsPad-1.0.5.1-setup.exe` dosyasını indirip çalıştır.
2. İstersen sağ üstten **TR** / **EN** dilini seç ve otomatik bulunan `LFS.exe` klasörünü doğrula.
3. **Kur** (zaten yüklüyse **Güncelle**) butonuna basıp oyunu başlat. Tuş atamaların ve `LfsPad.ini` ayarların korunur; `cfg.txt` içindeki `OutSim` kapalıysa otomatik açılır.

> [!NOTE]
> **Windows SmartScreen Uyarısı:** Kurucu ticari bir kod imzası sertifikasına sahip olmadığı için Windows ilk çalıştırmada uyarı gösterebilir. **Ek bilgi → Yine de çalıştır** ile devam edebilir, dilersen sürüm sayfasındaki `SHA-256` özetini karşılaştırabilirsin. LfsPad yalnızca yerel kontrolcü kancaları ve resmi InSim/OutSim arayüzünü kullanır.

<details>
<summary><strong>Gaz (RT) ve Freni (LT) ayrı eksen olarak ayarlama</strong></summary>

1. LFS içinde **Seçenekler → Kontroller** ekranında gaz ve fren eksenlerini **ayrı** seç.
2. **Eksenler / FF** sayfasına geç; **Gaz** için **Kaydırıcı 0** (`RT`), **Fren** için **Kaydırıcı 1** (`LT`) atayıp ikisinin yönünü de **düz** yap.
3. İki tetiği aynı anda sıktığında göstergelerin bağımsız hareket ettiğini doğrula.

</details>

<details>
<summary><strong>ZIP ile elle kurulum, kaldırma ve uzaktan InSim</strong></summary>

LFS kapalıyken `LfsPad-<sürüm>-win32.zip` arşivini çıkardığın klasörde PowerShell aç:

```powershell
# Kurulum
./tools/install.ps1 -GameDirectory 'C:\LFS'

# Güncelleme
./tools/install.ps1 -GameDirectory 'C:\LFS' -Update

# Kaldırma (LfsPad.ini ve diğer eklentiler korunur)
./tools/uninstall.ps1 -GameDirectory 'C:\LFS'
```

LfsPad varsayılan olarak `127.0.0.1` üzerindeki InSim portuna bağlanır. Ağdaki başka bir InSim aracına da izin vermek için `LfsPad.ini` içinde `[General]` altına `AllowRemoteInSim=1` ekleyip oyunu yeniden başlatabilirsin.

</details>

### Temel Tuşlar

| Eylem | Varsayılan Tuş | PlayStation |
|---|---|---|
| Gezinme | `D-pad` veya `Sol Analog` | `D-pad` veya `Sol Analog` |
| Seç / Geri | `A` / `B` | `Çarpı` / `Daire` |
| Sekme / Sayfa atlama | `LB` / `RB` · Listede hızlı sayfa `LT` / `RT` | `L1` / `R1` · `L2` / `R2` |
| Durdurma / Yarış menüsü | `Start` | `Options` |
| LfsPad Ayarlarını aç/kapat | Menüde `LT + RT` basılı tut | `L2 + R2` basılı tut |
| Hızlı ekran kısayolları | `Back + D-pad` | `Share/Create + D-pad` |
| Fare imleci | `Sağ Analog` oynat (anında) veya `R3` (kilitle) | `Sağ Analog` / `R3` |
| Klavye/Fare ↔ Gamepad | Fare/klavyeyle gizlenir · kola basınca devam eder | Otomatik |
| Sanal klavye (Türkçe Q) | `Y` (yazı alanlarında otomatik) | `Üçgen` |
| Pistte sinyal ve far | `D-pad` (`←/→` sinyal, `↓` dörtlü, `↑` far) | `D-pad` |
| 50 kısayol hızlı menüsü | `Back` + `D-pad` / `LB/RB` | `Share/Create` + `D-pad` / `L1/R1` |

Tüm ayrıntılar için **[KONTROLLER.md](KONTROLLER.md)**, sürüm geçmişi için **[CHANGELOG.md](CHANGELOG.md)** ve test kayıtları için **[VALIDATION.md](VALIDATION.md)** belgelerine göz atabilirsin.

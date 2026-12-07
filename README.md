<div align="center">

<img src="docs/assets/banner.svg" alt="LfsPad - Live for Speed için yerel kontrolcü desteği" width="100%" />

**🇹🇷 Türkçe** · [🇬🇧 English](README.en.md)

<p>
  <a href="https://github.com/bervictus/LfsPad/releases/latest">
    <img src="https://img.shields.io/github/v/release/bervictus/LfsPad?label=S%C3%BCr%C3%BCm&color=41FFC4&labelColor=0D1520" alt="Son Sürüm" />
  </a>
  <a href="https://github.com/bervictus/LfsPad/releases">
    <img src="https://img.shields.io/github/downloads/bervictus/LfsPad/total?label=%C4%B0ndirme&color=DAFF57&labelColor=0D1520" alt="Toplam İndirme" />
  </a>
  <img src="https://img.shields.io/badge/LFS-0.8C38%E2%80%930.8C41%20%C2%B7%200.8C43-D26220?labelColor=0D1520" alt="Desteklenen LFS Sürümleri" />
  <img src="https://img.shields.io/badge/Windows-32--bit-2B6CB0?labelColor=0D1520" alt="Windows 32-bit" />
  <img src="https://img.shields.io/badge/XInput%20%C2%B7%20PlayStation%20%C2%B7%20SDL3-38A169?labelColor=0D1520" alt="Kontrolcü Desteği" />
  <a href="LICENSE">
    <img src="https://img.shields.io/github/license/bervictus/LfsPad?label=Lisans&color=68A8FF&labelColor=0D1520" alt="MIT Lisansı" />
  </a>
</p>

**Live for Speed menülerinden garaja, piste ve RFS arayüzüne kadar tam gamepad desteği.**  
Yarış aç, araç ayarını ve rengini düzenle, Türkçe Q ekran klavyesiyle yazı yaz ve pistte titreşim ile direksiyon yardımıyla sür — oyunla birlikte otomatik yüklenir.

<p>
  <a href="https://github.com/bervictus/LfsPad/releases/latest"><strong>⬇️ Son Sürümü İndir</strong></a> ·
  <a href="#h%C4%B1zl%C4%B1-kurulum">Kurulum</a> ·
  <a href="#%C3%B6ne-%C3%A7%C4%B1kan-%C3%B6zellikler">Özellikler</a> ·
  <a href="#desteklenen-s%C3%BCr%C3%BCmler-ve-kontrolc%C3%BCler">Kontrolcüler</a> ·
  <a href="#temel-tu%C5%9Flar">Temel Tuşlar</a> ·
  <a href="#belgeler">Belgeler</a>
</p>

</div>

---

## Öne Çıkan Özellikler

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>🎛️ Yerel 3 Sütunlu Ayarlar Menüsü</h3>
      <strong>Seçenekler → LfsPad</strong> (veya menüde <code>LT + RT</code>) altında <strong>GENEL</strong>, <strong>SÜRÜŞ</strong>, <strong>KISAYOLLAR VE SÜRÜM</strong> ile sağdaki <strong>AYARLAR</strong> eylem sütunu ve yerel kaydırıcılar doğrudan oyun içine entegre edilir.
    </td>
    <td width="50%" valign="top">
      <h3>🧭 Tam Menü, Garaj ve RFS Gezinmesi</h3>
      D-pad veya sol analogla tüm butonlarda, listelerde ve kaydırıcılarda dolaş. <strong>R3</strong> ile fare imlecini aç; RFS yüklüyse <strong>LB + RB</strong> ile RFS imlecine geç.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>🏎️ Direksiyon Yardımı, Drift Modu ve Ölü Bölge</h3>
      Park ederken tam dönüşü korur; aracın gerçek dingil mesafesine göre <em>Dengeli</em>, <em>Güçlü</em> ve geniş açılı <em>Drift</em> desteği, <em>Yumuşak</em> / <em>Çok yumuşak</em> eğriler ve menüden ayrı <strong>Direksiyon ölü bölgesi</strong> ile <strong>Araç bazlı otomatik profil</strong> sunar.
    </td>
    <td width="50%" valign="top">
      <h3>📳 Titreşim Profilleri, ABS Kilitlenmesi ve Kol Testi</h3>
      OutSim ve InSim telemetrisine bağlı motor devri, vites, kayma, <strong>ön fren kilitlenmesi (ABS)</strong> ve darbe titreşimi; <em>Dengeli</em> / <em>Tutuş ve fren</em> / <em>Tam</em> ön ayarları, ayrı <code>LT</code>/<code>RT</code> kaydırıcıları ve <strong>Kontrolcümü test et</strong> ekranı içerir.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>⚡ Kısayollar, Sinyal/Far ve Klavye</h3>
      Sürüşte <strong>D-pad</strong> ile doğrudan sinyal ve far kontrolü, <strong>Back + LB/RB</strong> hızlı merkezinden (kilitlenebilir 4 kategorili panel) tüm <strong>50 LFS klavye kısayolu</strong> (selektör, pit hız sınırlayıcı, kontak, araç sıfırlama, F1–F8 hızlı mesajlar, far/sis, HUD), 3 oyuncu profili ve <strong>Y</strong> ile <strong>Türkçe Q</strong> ekran klavyesi.
    </td>
    <td width="50%" valign="top">
      <h3>🔄 Güvenli Güncelleyici ve Sürüş Göstergesi</h3>
      SHA-256 doğrulamalı oyun içi güncelleme denetimi, tek oyunculuda kol kopunca otomatik duraklatma, oyunun gördüğü eksenler (<em>Giriş</em>) ve anlık direksiyon yardımı / 4 tekerlek kayma <strong>Telemetri</strong> HUD’u.
    </td>
  </tr>
</table>

---

## Oyun İçi Ayarlar Görünümü

<div align="center">
  <img src="docs/assets/settings-preview.svg" alt="LfsPad üç sütunlu yerel ayarlar menüsü düzeni" width="96%" />
  <br />
  <sub><em>Yerel üç sütunlu <strong>Seçenekler → LfsPad</strong> arayüzü şeması.</em></sub>
</div>

---

## Hızlı Kurulum

1. **LFS’yi kapat** ve [Son Sürüm sayfasından](https://github.com/bervictus/LfsPad/releases/latest) `LfsPad-<sürüm>-rfs-setup.exe` kurucusunu indirip çalıştır.
2. Sol alttan **Türkçe** veya **English** seç, **İleri**’ye bas ve algılanan oyun klasörünü doğrula (gerekirse **Göz at** ile `LFS.exe` klasörünü seç).
3. **Kur**’a bas (zaten kuruluysa **Güncelle**’ye bas) ve oyunu başlat. Tüm ayarların ve tuş atamaların korunur.

> [!TIP]
> **0.4.0 ve üzeri sürümlerde oyun içi güncelleme:** Yeni sürümler açılışta denetlenir ve yarış dışında onay ekranıyla doğrudan oyun içinden indirilir; ayrıca **AYARLAR → Güncelleme denetle** düğmesinden istediğin an denetleyebilirsin.

<details>
<summary><strong>🎮 Gaz (RT) ve Freni (LT) ayrı eksenler olarak ayarlama</strong></summary>

1. LFS içinde **Seçenekler → Kontroller** ekranında gaz ve fren eksenlerini **ayrı** olarak seç.
2. **Eksenler / FF** sayfasına geç; **Gaz** için **Kaydırıcı 0** (sağ tetik `RT`), **Fren** için **Kaydırıcı 1** (sol tetik `LT`) seç ve ikisinin yönünü de **düz** yap.
3. İki tetiği aynı anda sıktığında göstergelerin birbirinden bağımsız hareket ettiğini doğrula.

</details>

<details>
<summary><strong>📦 ZIP paketiyle elle kurulum, kaldırma ve uzaktan InSim ayarı</strong></summary>

LFS kapalıyken `LfsPad-<sürüm>-rfs-win32.zip` arşivini açtığın klasörde PowerShell aç:

```powershell
# İlk kurulum
./tools/install.ps1 -GameDirectory 'C:\LFS'

# Güncelleme
./tools/install.ps1 -GameDirectory 'C:\LFS' -Update

# Kaldırma (LfsPad.ini ve RFS dosyaları korunur)
./tools/uninstall.ps1 -GameDirectory 'C:\LFS'
```

- LfsPad varsayılan olarak oyun başlangıç betiğindeki InSim portuna yalnızca yerel (`127.0.0.1`) bağlanır. Başka bir bilgisayardaki InSim aracına da izin vermek için `LfsPad.ini` içinde `[General]` altına `AllowRemoteInSim=1` ekleyip LFS’yi yeniden başlat.

</details>

<details>
<summary><strong>🔁 RFS uyumluluğu ve ilk 0.2.0 sürümünden geçiş</strong></summary>

- LfsPad `dxgi.dll` üzerinden yüklenir; RFS kendi `dinput8.dll` yükleyicisini güncellemeye devam edebilir.
- İlk `0.2.0` paketini kurduysan yeni kurulum EXE’sini bir kez çalıştırıp **Güncelle**’yi seç; eski yükleyici zinciri otomatik temizlenir. Kaldırmak için aynı kurucudan **LfsPad’i kaldır**’ı seçebilirsin.

</details>

---

## Desteklenen Sürümler ve Kontrolcüler

### Live for Speed (Windows 32-bit)

| LFS Sürümü | Durum | Not |
|---|---|---|
| **0.8C38** | Tam destek | Tüm menü, garaj, liste, yerel Seçenekler ve otomatik debriyaj profilleri doğrulandı |
| **0.8C39** | Tam destek | Tam RVA profili doğrulandı (`src/lfs_profile.hpp`) |
| **0.8C40** | Tam destek | Tam RVA profili doğrulandı (`src/lfs_profile.hpp`) |
| **0.8C41** | Tam destek | Tam RVA profili doğrulandı (`src/lfs_profile.hpp`) |
| **0.8C43** | Tam destek | Tam RVA profili doğrulandı (`src/lfs_profile.hpp`) |
| Diğer / yeni sürümler | AoB + Güvenli mod | İmza taramasıyla yerel menüyü bulmaya çalışır; uyuşmazsa bellek yamaları kapatılır, sürüş ve imleç çalışır |

### Kontrolcüler

| Kontrolcü | Bağlantı ve Notlar |
|---|---|
| **Xbox ve XInput uyumlu kollar** | Tak ve çalıştır. **Logitech F710** kullanıyorsan arkadaki anahtarı **X** konumuna al. |
| **SDL3 ile tanınan gamepad’ler** | USB veya Bluetooth desteği modele bağlı; titreşim için Windows sürücüsünün motor desteği gerekir. |
| **DualShock 4 / DualSense / Edge** | USB veya Bluetooth; titreşim için USB bağlantısı önerilir. |
| **Sixaxis ve DualShock 3** | Windows’ta okuma için uyumlu sürücü gerekir (Sony `sixaxis.sys` için [tuş rehberine](KONTROLLER.md#menüde-hangi-tuşu-kullanacağım) bak). |
| **PS1 ve PS2 kolları** | Eksen ve tuşları Windows’a tanıtan uyumlu bir USB adaptörü gerekir. |

> [!NOTE]
> Logitech F710 gerçek LFS oturumlarında doğrulanmıştır; PlayStation tuş düzeni ve tetikleri sanal kontrolcülerle test edilmiştir. Fiziksel USB/Bluetooth PlayStation testleri ve ayrıntılı doğrulama kayıtları için [VALIDATION.md](VALIDATION.md) dosyasına göz atabilirsin.

---

## Temel Tuşlar

| Eylem | Varsayılan Tuş | PlayStation |
|---|---|---|
| Düğmelerde gezinme | `D-pad` veya `Sol Analog` | `D-pad` veya `Sol Analog` |
| Seç / Geri dön | `A` / `B` | `Çarpı` / `Daire` |
| Sekme veya sütun değiştir | `LB` / `RB` | `L1` / `R1` |
| Yarış / Durdurma menüsü | `Start` | `Options` |
| **LfsPad Ayarlarını Aç / Kapat** | Menüde `LT + RT` basılı tut | `L2 + R2` basılı tut |
| Hızlı ekran kısayolları | `Back + D-pad` | `Share/Create + D-pad` |
| Fare imlecini aç | `R3` (sağ analoga bas) | `R3` |
| Ekran klavyesi (Türkçe Q) | `Y` | `Üçgen` |
| RFS fare imleci | `LB + RB` | `L1 + R1` |
| Sürüşte sinyal ve ön farlar | `D-pad` (`←/→` sinyal, `↓` dörtlü, `↑` far) | `D-pad` |
| Sürüşte tüm LFS klavye kısayolları (50 komut) | `Back` tut + `D-pad` veya `Back` açılınca `LB/RB` | `Share/Create` + `D-pad` / `L1/R1` |

Tüm kısayol düzenleme, profil adlandırma, tuş atama, garaj/tekrar kontrolleri ve geliştirme tanılama kısayolları için **[Tuş ve Kullanım Rehberi’ne (KONTROLLER.md)](KONTROLLER.md)** bak.

---

## Kaynaktan Derleme

<details>
<summary><strong>🛠️ Windows üzerinde CMake + Ninja ile derleme ve kurucu oluşturma</strong></summary>

Windows’ta CMake ve Ninja kuruluysa proje dizininde PowerShell açıp şu iki betiği çalıştır; çıktı paketleri ve kurucu EXE `artifacts/` altında oluşur:

```powershell
./tools/build.ps1
./tools/build-setup.ps1
```

</details>

---

## Belgeler

| Belge | İçerik |
|---|---|
| 📘 [KONTROLLER.md](KONTROLLER.md) / [CONTROLS.md](CONTROLS.md) | Ayrıntılı tuş rehberi, menü kısayolları, profiller, direksiyon yardımı ve titreşim ayarları (TR / EN) |
| 🏗️ [ARCHITECTURE.md](ARCHITECTURE.md) | Yükleme zinciri, InSim / OutSim telemetrisi, yerel LFS Seçenekler entegrasyonu ve modül yapısı |
| 📋 [CHANGELOG.md](CHANGELOG.md) | `v0.1.0` sürümünden `v0.12.1` sürümüne değişiklik geçmişi |
| ✅ [VALIDATION.md](VALIDATION.md) | Otomatik çekirdek, sanal kontrolcü ve kurulum test kayıtları |
| 🔒 [SECURITY.md](SECURITY.md) | Yerel InSim ağı, SHA-256 doğrulamalı güncelleme politikası ve açık bildirim rehberi |
| ⚖️ [LICENSE](LICENSE) | MIT Lisansı (üçüncü taraf lisanslar paket içinde yer alır) |

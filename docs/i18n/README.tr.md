<div align="center">

<img src="../../docs/assets/banner.svg?v=1.1.3" alt="LfsPad - Live for Speed gamepad desteği" width="100%" />

[English](../../README.md) | **Türkçe** | [Deutsch](README.de.md) | [Français](README.fr.md) | [Español](README.es.md) | [Português (BR)](README.pt-BR.md) | [Polski](README.pl.md) | [Русский](README.ru.md)

</div>

# LfsPad

LfsPad, **Live for Speed** (`0.8C38`-`0.8C45` ve `0.8D`) için oyun içi gamepad desteği ekler. Oyunla birlikte `dxgi.dll` olarak yüklenir, ayarlarını **Seçenekler -> Kontroller -> Gamepad** sekmesine (ek ayarları **Görünüm** ve **Diğer** sekmelerine) koyar ve fare ya da klavyeye dokunduğunuzda menü katmanını gizler.

Arayüz ve kurulum aracı 8 dili destekler: **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski ve Русский**. Varsayılan ayar `Language=auto` ile LFS dilini izler; isterseniz **Seçenekler -> Diğer** sekmesinden sabit bir dil seçebilirsiniz.

## Özellikler

### Menüler, garaj ve yazı girişi
Ana menü, tekrarlar, sunucu ve mod listeleri, garaj sekmeleri, renkler ve 3B araç görüntüleyicide D-pad ya da sol analogla gezebilirsiniz. `LT`/`RT` uzun listelerde sayfa atlar ve kaydırıcılarda hızlı adım atar (`Sol`/`Sağ` kaydırıcıyı doğrudan değiştirir). Sağ analogu oynatınca düğme üstünde yavaşlayan imleç açılır (`R3` kilitler). Modlar ve Sunucular'da `Y` doğrudan arama kutusuna gider; alt ekranlarda `Start` birincil onay düğmesine basar.

Menüde fare oynatılırsa veya klavyeden yazılırsa odak çerçevesi, köşe ipuçları, imleç ve otomatik klavye gizlenir; sürüş etkilenmez. Kola dokununca odak farenin altındaki öğeye döner.

Sanal klavye etkin dile göre düzenlenir (Türkçe Q, EN QWERTY, DE QWERTZ, FR AZERTY, ES/PT aksanlı QWERTY, PL QWERTY, RU ЙЦУКЕН). Standart metin pencerelerinde, sohbette (`T`), Modlar Ara/Yazar ve Sunucular Ara kutularında kendiliğinden açılır; alttaki kutuları kapatmamak için alanın üstünde durur.

### Sürüş hissi ve titreşim
Direksiyon yardımı (`Dengeli`, `Güçlü`, `Drift` veya `Kapalı`) aracın dingil mesafesine ve hıza göre çalışır, park ederken tam dönüşü korur. **Sürüş & Pedallar** sekmesinde direksiyon eğrileri (`Yumuşak`, `Çok yumuşak`), direksiyon ve tetik ölü bölgeleri, ayrı gaz/fren eğrileri, Soft-ABS fren kilidi desteği ve dört hazır şablon (`Yol / GT`, `Formula`, `Drift`, `Ham (Saf)`) bulunur.

Titreşim OutSim ve InSim verisiyle devir, vites, kayma ve darbelere tepki verir. Xbox One/Series kollarında `Windows.Gaming.Input` ile tetik titreşimi, USB DualSense kollarında adaptif tetik ve devir/pit/ABS LED desteği vardır.

### Kısayollar ve katmanlar
Pistte D-pad varsayılan olarak sinyal ve farları açıp kapatır. İsteğe bağlı hızlı tuş + D-pad dört ek komut çalıştırır. `Back` tuşuna kısa basıp bırakınca (veya D-pad'e basmadan tutunca) 38 LFS komutlu 4 sekmeli Hızlı Menü (`Sık Kullanılan`, `Işıklar`, `Görüş / HUD`, `Yarış ve Pit`) açılır. Pite dönme, aracı sıfırlama, izleyiciye geçme ve oylamalar 2 saniye içinde ikinci onay ister.

İsteğe bağlı ikincil katman (`LB`, `RB`, `L3`, `R3`, `Back`) ve uzun basış katmanı LFS Kontroller ekranında atanabilen 28 sanal DirectInput tuşu ekler.

### Yükleme ve güncelleme
LfsPad `dxgi.dll` üzerinden yüklendiği için `dinput8.dll` eklentileriyle çakışmaz. Listede olmayan LFS sürümlerinde imza taraması (AoB) yapılır; eşleşme bulunamazsa menü kancaları kapalı kalır, sürüş ve imleç çalışmaya devam eder. Güncellemeler GitHub üzerinden HTTPS ile denetlenir ve kurulumdan önce SHA-256 özeti kontrol edilir.

## Kurulum

1. LFS'yi kapatın, [Son Sürüm sayfasından](https://github.com/bervictus/LfsPad/releases/latest) `LfsPad-1.1.3-setup.exe` dosyasını indirip çalıştırın.
2. Gerekirse sağ üstten dil seçin ve `LFS.exe` dosyasının bulunduğu klasörü doğrulayın.
3. **Kur** (zaten yüklüyse **Güncelle**) düğmesine basın ve oyunu başlatın. Mevcut `LfsPad.ini` ve tuş atamalarınız korunur; `cfg.txt` içinde `OutSim Mode 0` varsa otomatik açılır.

> [!NOTE]
> **Windows SmartScreen:** Kurucu ticari kod imzası taşımadığı için Windows ilk açılışta uyarı gösterebilir. **Ek bilgi -> Yine de çalıştır** diyebilir ya da önce sürüm sayfasındaki SHA-256 özetini kontrol edebilirsiniz.

## Belgeler

Tuş rehberi: [TR](../../KONTROLLER.md) | [EN](../../CONTROLS.md) | [DE](CONTROLS.de.md) | [FR](CONTROLS.fr.md) | [ES](CONTROLS.es.md) | [PT-BR](CONTROLS.pt-BR.md) | [PL](CONTROLS.pl.md) | [RU](CONTROLS.ru.md)

Teknik belgeler: [ARCHITECTURE.md](../../ARCHITECTURE.md) | [CHANGELOG.md](../../CHANGELOG.md) | [VALIDATION.md](../../VALIDATION.md) | [SECURITY.md](../../SECURITY.md) | [LICENSE](../../LICENSE)

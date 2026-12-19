# LfsPad mimarisi

[Ana Sayfa (TR)](README.md) · [Home (EN)](README.en.md)

LfsPad, Windows için 32 bit LFS **0.8C38** (`77606E57885FEC33CDDABDFD2271D2F181C65806C2D7EC0049654BD5487D8A52`), **0.8C39** (`B7E3BB23288C907F5060075BCDD9ACCF9B7BB26ED57AD76BBE3A3404DA76E881`), **0.8C40** (`A3E1C4F0E2A5343FE8DD008EB6B77BB967128CD1F2C4B63E8EC2A113901140E7`), **0.8C41** (`B592128078E33D30D3971EE1FA81A4BC613229312F1267D1096942A8E749923E`), **0.8C43** (`E5E85A95B9B735AF45A8CDDAB4273C9CDCA4868D47C1A17952362BC65D0D5EAC`) ve **0.8C45** (`69708C8E191CCA1DA7C6EBD437BF90BE2659A48D9123A2243B02ACDF9ED14385`) ve **0.8D** (`B6C35684C8E6719B61216B709D2E6F6761587B01ECA24F36C3401BF448D9994A`) sürümlerini doğrulanmış profillerle destekler. Aşağıdaki örnek adresler 0.8C38 baz alınarak listelenmiştir; desteklenen sürümlerin RVA eşlemeleri `src/lfs_profile.hpp` dosyasında tutulur. Başka bir sürümde aynı adresler farklı kodu gösterebilir. Oyun EXE'si ve oyun varlıkları dağıtıma dahil değildir.

## Yükleme ve çizim

`dxgi.dll`, LfsPad’i oyunla birlikte yükler ve DXGI çağrılarını mutlak sistem yolundaki Windows kitaplığına aktarır; bu sayede `dinput8.dll` kullanan üçüncü parti eklentilerle çakışmaz. DLL_PROCESS_ATTACH aşamasında LFS’nin çözülmüş DirectInput ve Winsock girişleri bağlanır. Dosya doğrulaması ve grafik kurulumu Windows yükleyici kilidinin dışında yapılır.

Oyun `CreateDXGIFactory1` çağırdığında factory `CreateSwapChain`, swapchain `Present` ve `ResizeBuffers` yolları bağlanır. Dear ImGui DX11 backend çizim durumunu korur. Render target ve depth view ayrıca saklanıp geri verilir. Resize öncesi kendi render target referansı bırakılır. Gerçek WM_DESTROY/WM_NCDESTROY ve DLL ayrılması giriş yakalamayı kapatır. WM_CLOSE tek başına kapanış sayılmaz.

## Sürüş titreşimi

Doğrulanmış LFS **0.8C38–0.8C45 ve 0.8D** çalıştırılabilir dosyalarındaki Winsock gönderme çağrıları, belgelenen `OutSimPack2` (`LFST`, 280 bayt) telemetrisinin bir kopyasını motor sürücüsüne aktarır. Var olan UDP hedefi, paket ve gönderme sonucu korunur. Sürüş verisinin sahibi InSim'de yerel insan sürücünün kimliği ile görünen sürücünün kimliği karşılaştırılarak doğrulanır.

`rumble.hpp` paket çözümleme ve titreşim hesabını, `rumble.cpp` iki XInput motoruna çıkışı yönetir. Odak kaybı ve pencere kapanışında motorlar sıfırlanır. Görüntü karesi gelmediğinde son çıkış 160 ms sonra süresi dolmuş sayılır ve Windows zamanlayıcısı motorları sıfırlar.

`insim.cpp` sürüş sırasında `SMALL_AII` ile etkin yerel aracın hız, ivme, devir ve vites verisini sorgular. OutSim 65 ms içinde güncellenmezse taze InSim yanıtı devreye girer. Geri dönüşte türev tabanlı darbe hesabı eski kaynağın zamanını ve süspansiyon değerlerini kullanmaz. XInput motor komutu aynı şiddette kalsa da 100 ms'de bir yenilenir.

## Yerel ayarlar entegrasyonu

LfsPad ayarları doğrudan LFS’nin **Seçenekler → Kontroller → Gamepad** alt sekmesi ile **Seçenekler → Görünüm** ve **Seçenekler → Diğer** sekmelerine entegre edilir. Değişiklikler anında `LfsPad.ini` dosyasına yazılır (kaydırıcılar kısa gecikmeyle) ve arayüz dili otomatik olarak LFS’nin canlı dil kod sayfasını izler.

## Menü profili (0.8C38 referansı)

| Alan | RVA / yerleşim |
|---|---|
| Öğe sayısı | `0x28c994`, signed int |
| Kareye ait öğe tablosu | `0x28ca20`, her öğe 52 byte |
| Yerel metin penceresi işaretçisi | `0x49c298`; metin penceresi `base+0x95ec20` |
| Yarış içi durdurma menüsü | Etkin modal `0x49c298` ile aynı owner ve `0x8e310` callback'i olan görünür düğmeler |
| Yarışı bitir | Aynı menü callback'i, tür 3 ve value 5. Kontrolcü onayı 700 ms tutulunca normal fare yoluyla etkinleşir. |
| Garaj sekme callback'i | `0x141220`, tür 0 |
| Ana menü başlangıç öğesi | Callback `0x84750`, tür 9, value 5 (Training/Eğitim) |
| Seçili sekme renk işaretçisi | `base+0x43b330` |
| Kaydırıcı | Tür 40 merkez; önceki ID tür 44 azalt; sonraki ID tür 43 artır |
| Liste satırları | Tekrar adı `0x1372d0`, sunucu adı `0xa6d60`, mod aracı adı `0xf3f60`, hepsi tür 0 |
| Liste kaydırması | Aynı owner'a ait tür 42. Text, extra ve style ilk satırı, son görünür satırın bir sonrasını ve toplamı taşır. |

Öğe düzeni dört float NDC sınır (0), value (16), text (20), extra (24), style (28), byte type (32), byte codepage (36), colour pointer (40), owner (44), callback (48) alanlarından oluşur. Gezinme çeviriden bağımsız geometridir. Mod, yalnızca tanınan liste adlarını sınırlı uzunlukta okuyup seçimi oturum boyunca bir hash ile hatırlar. Normal fare yolu yerel öğeleri etkinleştirir ve listeyi kaydırır.

Mod, LFS’nin düğme tablosuna yazdığı öğeleri okuyabilir. Harici eklentilerin kendi çizdiği pencereler tabloda görünmez. LFS’de bazı pasif düğmelerin de geri çağrı adresi vardır. Bir düğmenin seçilebilir olduğunu anlamak için ekrandaki davranışını da kontrol etmek gerekir.

Üçüncü parti özel pencereler açıkken gerektiğinde menü imleci modu kullanılabilir. Sağ analog Windows imlecini hareket ettirir. Onay, sürükleme ve kaydırma mevcut fare yordamlarını kullanır. Menüden çıkıldığında veya oyun odağı kaybolduğunda sentetik basış bırakılır. Tutulan kontrolcü girdileri nötre dönene kadar DirectInput’a aktarılmaz.

Garaj kökü, etkin modalın `0xb1780` görüntüleyici düğmesiyle tanınır. Görüntüleyicide aynı sahibe ait aydınlatma ve LOD kontrolleri (`0xb2dd0`, `0xb2de0`) aranır. Sahne ile alt düğmeleri ayıran sınır görünür düğmelerin dikey konumundan alınır.

Garaj ayar satırları `0xb4420` ve `0xb4440`, kişisel renkler `0xb4650`, kaplama satırları `0x13dbe0` olarak tanınır. Aynı modaldaki listeler ayrı tutulur. Gerektiğinde odaktaki listeye ait tür 49/50 okları normal fare yoluyla kullanılır. Oklar ve tür 42 çubuğu ortak değer, sahip ve geometriyle eşleştirilir. Garajda ve görüntüleyicide doğrulanan tür 38/39 RGB ve parlaklık çubukları, okunabilir bileşen değeri ve yerel aralık üzerinden hesaplanan kısa bir sürüklemeyle değişir.

Görüntüleyici, sağ analogdan yerel sol fare sürüklemesi ve tetiklerden tekerlek adımı üretir. Yalnızca bu ekranda kullanılan Rx/Ry ve birleşik Z eksenleri sürüşe geçerken nötre dönmelerine kadar süzülür. Odak veya ekran değişiminde sanal fare basışı bırakılır. Ana menü odağı oturum boyunca düğme değeriyle saklanır. Durdurma menüsüne ilk girişte `0x8e310` geri çağrısının tür 5 ve değer 0 olan düğmesi öne alınır. Seçenekler sayfasında tür 4 kategorileri `0x111760` üzerinden tanınır ve mevcut sekme gezinmesine katılır.

## Giriş ve durum

XInput Windows sistem DLL'inden okunur. XInput dışında tanınan gamepad’ler, LfsPad DLL’ine statik bağlanan SDL’nin gamepad arayüzünden alınır. SDL girdisi, menülerin kullandığı standart tuş ve eksen biçimine çevrilir. Otomatik seçim bağlı kontrolcüyü korur ve ilk seçimde XInput’a öncelik verir. Ekran, odak veya bağlantı değişiminde basılı tuşların ve sol analoğun nötre dönmesi beklenir. Tekrar gecikmesi 350 ms, tekrar aralığı 95 ms’dir.

Sürüş LFS’nin kendi DirectInput aygıtı üzerinden devam eder. Benzersiz yerel gamepad VID/PID eşleşmesi varsa SDL’nin tetik değerleri LFS’nin ayrı kaydırıcılarına iletilir. Bluetooth’un gelişmiş rapor modu, yerel DirectInput okumalarının devam etmesi için kapalı tutulur. [SDL’nin rapor modları](https://wiki.libsdl.org/SDL3/SDL_HINT_JOYSTICK_ENHANCED_REPORTS)

Doğrudan tuş ataması, atanabilen tüm tuşlar bırakılınca tek bir yeni tuş basışını kabul eder. Aynı örnekte birden çok tuş varsa atama, tuşlar bırakılana kadar bekler. Atama sırasında normal ayar ve menü komutları bekler. Odak kaybı, cihaz kaybı veya yuva değişimi bekleyen atamayı iptal eder. Dolu atamalar mevcut eşleme değiştirme yordamını kullanır. Eşlemeler anında INI'ye yazılır.

### InSim bağlantısı

LfsPad, oyun durumunu InSim v10 üzerinden UDP ile okur. Desteklenen LFS **0.8C38–0.8C45 ve 0.8D** sürümlerinde modun kullandığı portun TCP ve UDP dinleyicileri varsayılan olarak `127.0.0.1` adresine bağlanır. Başka bir bilgisayardaki InSim aracı bu porta bağlanacaksa `LfsPad.ini` dosyasının `[General]` bölümüne `AllowRemoteInSim=1` yazıp LFS’yi yeniden aç. Bu ayar, portun LFS’nin normal ağ ayarlarıyla açılmasını sağlar. LfsPad’in kendi bağlantısı yine yerel kalır.

STA ve CIM paketlerinden oyun, menü ve metin durumu okunur. Her UDP datagramının paket sınırları işlenmeden önce doğrulanır. Bilinmeyen veya beş saniye güncellenmeyen durumda normal sürüş girişleri serbest bırakılır. Native metin penceresi ayrıca algılanır. Soket miras bırakılamaz. Mevcut LfsAutomatic yardımcısının CreateProcessA çağrısında parent handle mirası kapatılır; diğer süreç başlatma çağrıları aynen iletilir.

DirectInput vtable'ları nesne kimliğini koruyacak şekilde yerinde yönlendirilir. XInput olarak tanınan cihazlarda `SetDataFormat` ile oyunun istediği kontrol konumları kaydedilir. Menüde düğmeler ve POV nötrlenir. Yarış içi durdurma menüsünde eksenler de nötrlenir. Konum eksenleri `DIPROP_RANGE` ile okunan aralığın merkezine, göreli ve türetilmiş eksenler sıfıra alınır. `GetDeviceData` olayları da aynı menü politikasına göre süzülür. Menüden sürüşe geçişte tüketilmiş düğmeler bırakılana kadar düğme filtresi sürer.

LFS **0.8C38–0.8C45 ve 0.8D** bir `GUID_Slider` nesnesi bulunduğunda `DIJOYSTATE2` içindeki iki kaydırıcıyı kaydeder. Doğrulanmış mutlak veri biçiminde bu alanlar boşsa ve XInput cihazı yerel bir kaydırıcı sunmuyorsa mod bir kaydırıcı tanımlar. Sağ ve sol tetik, gaz ve fren için ayrı ayrı 0–65535 aralığına çevrilir. Menü süzmesi, odak veya bağlantı kaybı ve belirsiz cihaz eşlemesi halinde iki pedal da bırakılmış değerini alır. Eksenler / FF sayfası LT+RT'yi pedal testi için kullanır.

Telemetri HUD'u veya direksiyon yardımı etkin olduğunda `GetDeviceState` tamponu örneklenir; ham veriler günlüğe yazılmaz. [XUSB eşlemesi](https://learn.microsoft.com/en-us/windows/win32/xinput/directinput-and-xusb-devices) · [DirectInput durum tamponu](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee418260(v=vs.85))

Tekrar denetimi yerel InSim'den `TINY_RIP` ile dosya türü, konum ve süreyi doğrular. `IS_RIP` sarma isteği tek seferde bir tane bekler ve duraklatma durumunu korur. Hızlı menü ve 38 sürüş klavye kısayolu (`driving_shortcuts.hpp`), yalnızca pistte yerel insan sürücü etkinken `/light`, `/press` ve `/shift` komutlarını `IS_MST` ile gönderir. `D-pad + kısayol` modunda doğrudan D-pad (`drivingPovMask`), `Back` kısayol hub'ı açıkken de `A/B/LB/RB/POV` (`quickHubDrain`) bırakılana kadar DirectInput'tan süzülür.

Bağlantı kurtarma, önceden bağlı etkin XInput yuvasının `ERROR_DEVICE_NOT_CONNECTED` sonucuyla başlar. Çevrimiçi yarışta uyarı gösterilir. Çevrimdışı sürüşün ayrımı için `ISS_GAME`, `ISS_MULTI`, `ISS_REPLAY` ve `TINY_RIP` yanıtı kullanılır. Oyun odaktayken güvenli yarış ekranında `/press p` bir kez gönderilir. LFS `ISS_PAUSED` ile duraklamayı bildirince A onayı beklenir. Yeniden bağlanma otomatik devam ettirmez. Mod kendi başlattığı duraklatma sırasında sürüş girişini nötr tutar ve devam eden onay basışını bırakılana kadar süzer. [InSim protokolü](https://www.lfs.net/programmer/insim) · [XInputGetState](https://learn.microsoft.com/en-us/windows/win32/api/xinput/nf-xinput-xinputgetstate)

Türkçe Q klavye Unicode giriş üretir. Metin/parola içeriği kopyalanmaz, çizilmez veya günlüğe yazılmaz; alan sınırları ve maskeleme oyunda kalır. INI sekiz tuş eşlemesi, cihaz seçimi, ölü bölge, sürüş/pedal ve imleç ayarlarını saklar.

## Dosyalar

`lfs_profile.hpp`, `lfs_scanner.hpp`: desteklenen LFS sürümlerinin SHA-256 ve RVA profilleri ile bilinmeyen sürümlerde PE32 `.text` AoB tarayıcısı (`discoverLfsProfileFromImage`, `"auto (AoB)"`).
`car_specs.hpp`: 20 resmî LFS aracı için dingil mesafesi tablosu (`carWheelbase`) ve `IS_NPL` kod çözücü.
`controller_axes.hpp`: direksiyon eğrileri (`curvedSteering`), ayrık gaz/fren eğrileri (`shapedPedal`), `SoftAbsState`, `DIDFT_ANYINSTANCE` directInput buton indeksi çözümü.
`driving_shortcuts.hpp`, `driving_presets.hpp`: 38 LFS sürüş komutu kataloğu (3 kategori), `IndicatorToggleTracker`, `HeadlightFlashState`, `DangerousShortcutGuard`, kilitlenebilir `QuickHubState` ve tek tıkla sürüş şablonları.
`runtime_state.hpp`, `runtime_internal.hpp`, `runtime.cpp`: çekirdek kare döngüsü (`frame()`), DX11 başlatma/kapanış, `windowProc` ve modüller arası paylaşılan durum.
`runtime_shortcuts.cpp`: hızlı işlem merkezi (`QuickHubRuntime`), doğrudan D-pad ve kısayol çakışma yönetimi.
`runtime_settings.cpp`: yerel ayar sayfası girdi işleme, anlık `LfsPad.ini` kaydetme ve kontrolcü tuş etiketleri.
`runtime_driving.cpp`: direksiyon yardımı, Soft-ABS, sürüş titreşimi, tetik geri bildirimi ve telemetri HUD güncellemesi.
`runtime_menu.cpp`: ekran/liste seçim eşlemesi ve yerel menü/imleç/garaj gezinimi.
`config.cpp`: `LfsPad.ini` okuma/yazma ve eski `InputMonitor` anahtarından geriye dönük geçiş.
`updater.cpp`: oyun içi WinHTTP + JSON GitHub güncelleme akışı ve bildirim penceresi.
`menu_nav.cpp`: LFS menü öğe tarayıcısı, anlık görünüm/etiket önbelleği, liste kaydırma ve garaj/renk/görüntüleyici denetimi.
`hud.cpp`: kontrolcü simgeleri, köşe ipuçları, devir/vites/ABS/pit telemetri HUD'u ve 4 sekmeli hızlı merkez çizimleri.
`keyboard.cpp`: Türkçe Q / English QWERTY ekran klavyesi.
`settings_ui.cpp`: üç sütunlu yerel ayarlar içeriği (`paintNativeSettings()`, `paintNativeDisplayExtras()`, `paintNativeMiscExtras()`), tuş atamaları, sürüş kısayolları ve sürüş hissi/donanım alt görünümleri.
`native_options.cpp`: desteklenen LFS sürümlerinin **Seçenekler → Kontroller** alt sekme çubuğuna `Gamepad` sekmesini, **Görünüm** ve **Diğer** sekmelerine çakışmasız ek satırları enjekte eder ve `WM_CLOSE`/çıkış sarmasını yönetir.

`controllers.cpp`, `controller_internal.hpp`: XInput ve SDL3 gamepad keşfi, yuva seçimi ve durum okuma.
`controller_wgi.cpp`: dinamik `Windows.Gaming.Input` COM köprüsü (Xbox Impulse Triggers tetik titreşimi).
`controller_haptics.cpp`: titreşim yönlendirme, SDL3 DualSense adaptif tetik efektleri, tetik titreşimi ve RGB LED yönetimi.
`platform.cpp`, `dinput_hook.hpp`, `dinput_hook.cpp`: `dxgi.dll` yükleme zinciri, profil/AoB doğrulama, DXGI/InSim/OutSim kancaları ile ayrıştırılmış DirectInput8 veri biçimi, ayrık pedal, sanal tuş katmanı ve direksiyon şekillendirme kancaları.
`insim.cpp`: süreç içi yerel durum bağlantısı (`IS_NPL` + `SMALL_AII` `ShowLights`).
`tools/setup/LfsPadInstaller.cs`, `LfsPadSetup.cs`: sıfır PowerShell bağımlılıklı saf C# kurulum, güncelleme, kaldırma ve tanılama/onarım motoru.

## Kurulum betikleri

Kurulum EXE’si tamamen kendi içindeki C# kurulum motorunu (`tools/setup/LfsPadInstaller.cs`) çalıştırır ve PowerShell'e ihtiyaç duymaz; oyun içi güncelleyici ve taşınabilir ZIP paketi ise aynı yedekleme, sürüm kontrolü ve `cfg.txt` OutSim kurulumunu PowerShell betikleriyle yürütür.

ZIP paketinde de aynı betikler bulunur. LFS kapalıyken paketi çıkardığın klasörde PowerShell aç.

```powershell
# İlk kurulum
./tools/install.ps1 -GameDirectory 'C:\LFS'

# Güncelleme
./tools/install.ps1 -GameDirectory 'C:\LFS' -Update

# Kaldırma
./tools/uninstall.ps1 -GameDirectory 'C:\LFS'
```

Kurucu, eski kurulumları kayıtlı SHA-256 özetleriyle doğrular. Eski LfsPad yükleyicisi hâlâ `dinput8.dll` olarak duruyorsa kurucu zincirdeki özgün dosyayı geri yükler. Mevcut başka bir eklenti bu dosyayı güncellemişse kurucu onu yerinde bırakır. Oyun klasöründe başka bir DXGI modu varsa kurulum durur. Kaldırma sırasında `LfsPad.ini` ve diğer `dinput8.dll` eklentileri korunur.

## Otomatik güncellemeler

Oyun açıldığında veya kullanıcı elle denetim istediğinde oyun içi güncelleyici (`src/updater.cpp`), WinHTTP + TLS 1.2/1.3 ile GitHub sürüm bilgilerini doğrudan bellek içinde okur ve doğrular. Kullanıcı onayından sonra ayrı bir süreç (`addons/LfsPad/update/update.ps1 -Phase Install`), belirli sürümün Windows ZIP dosyasını indirip beklenen boyut ve SHA-256 özetini doğrular. Yalnızca beklenen DLL ve güncelleme betikleri çıkarılır. DLL’nin x86 biçimi doğrulandıktan sonra LFS’ye InSim üzerinden temiz kapanma isteği gönderilir. Kurulum kilidi altında DLL, güncelleme betikleri ve kurulum kaydı hep birlikte değiştirilir. İşlem ardından LFS’yi aynı klasörden yeniden açar.

**Seçenekler → Diğer → Açılışta güncelleme** seçeneği `LfsPad.ini` içindeki `[General]` bölümüne kaydedilir. Oyun içi güncelleyici GitHub’daki `LfsPad-<sürüm>-win32.zip` dosyasını kullanır (eski paket adlarıyla da geriye dönük uyumludur).

Yedekler oyun klasöründe `addons/LfsPad/backups` altında tutulur; güncellemeler özgün yedek klasörünü koruyarak son 3 `update-*` / `worker-*` / `repair-*` yedeğini saklar ve daha eskilerini temizler.

Fiziksel kontrolcü, çekirdek ve kurulum testleri [VALIDATION.md](VALIDATION.md) dosyasında kayıtlıdır.

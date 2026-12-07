# LfsPad tuş rehberi

[Ana Sayfa](README.md) · **Türkçe** · [English](CONTROLS.md)

**Seçenekler → LfsPad**’i aç veya bir menüde iki tetiği birlikte tut. Sol sütunda tüm ayarlar ve kaydırıcılar yer alır; **LB/RB** ile sağdaki **AYARLAR** eylem sütunu arasında geçersin. **GENEL → Dil** satırını sağ/sol veya A ile değiştir, **Kaydet** ile onayla veya **B** ile vazgeç.

**Kontrolcü simgeleri** satırı, köşelerdeki normal tuş ipuçlarını açar veya kapatır. Kapatınca atama, kısayol ve onay gibi anlık yönlendirmeler yazıyla görünür.

**GENEL → Oyuncu profili** satırında sol/sağ veya A ile üç profil arasında geç. Yeni seçtiğin profil o anki LfsPad kontrolcü ayarlarını kopyalar. Tuş atamaları, analog ölü bölgesi, imleç hızı, titreşim, simgeler ve menü kısayolları her profilde ayrı kaydedilir. Bu satırdayken **X** (veya sağ sütundaki **Profili adlandır**) ekran klavyesini açar. Adı yazıp **Start** ile onayla, sonra **Kaydet** ile sakla. **B**, ana ayarlar ekranında kaydedilmemiş değişiklikleri iptal eder. LFS’nin sürüş eşlemelerini oyunun **Seçenekler → Kontroller** menüsünden yönet.

## Menüde hangi tuşu kullanacağım?

| Yapmak istediğin | Varsayılan tuş |
|---|---|
| Düğmeler arasında dolaşmak | D-pad veya sol analog |
| Seçmek / geri dönmek | A / B |
| Sekme veya liste sayfası değiştirmek | LB / RB (sekmeler ve listeler) · Listelerde hızlı sayfa için LT / RT |
| Kaydırıcı (Slider) hızlandırmak | Sol / Sağ (basılı tutunca hızlanır) · Hızlı adım için LT / RT |
| Oyun menüsünü açmak | Start |
| LfsPad ayarlarını açmak veya kapatmak | Menüde LT ve RT’yi birlikte kısa süre basılı tut |
| İmleci açmak | Sağ analoğu oynat (otomatik; D-pad/sol analogla odak moduna döner) veya R3 (kilitle/kapat) |
| İmleci kullanmak | Sağ analogla hareket et (düğme üstünde hassaslaşır). A ile tıkla, X ile sağ tıkla. Sürüklemek için A’yı basılı tut. D-pad yukarı/aşağı veya LT/RT sayfayı kaydırır. |
| Klavye / fareye geçmek | Fareyi oynattığında veya klavyeye bastığında gamepad menü katmanı otomatik gizlenir; kola dokununca farenin altındaki düğmeden devam eder (pistte sürüş etkilenmez). |
| Yazı yazmak | Y ile Türkçe Q klavyeyi aç. Y büyük/küçük harfi değiştirir, X siler, Start yazıyı onaylar. |

Standart metin pencerelerinde (sürücü adı, plaka, ayar/tekrar kaydetme, kilit açma, sunucu IP/şifre), oyun içi sohbette (`T`), Modlar ekranındaki **Ara / Yazar** ve Çoklu Oyuncu Sunucular ekranındaki **Ara** alanlarında gamepad ile odaklandığında sanal klavye kendiliğinden açılır (ekranın altındaki kutuları kapatmamak için alanın üstüne yerleşir). **Tamam** (veya **Start**) yazıyı uygular, **B** düzenlemeyi kapatır. Klavyedeki tuşlara fareyle de basabilirsin.

**PlayStation’da** A, B, X ve Y sırasıyla **Çarpı, Daire, Kare ve Üçgen**. LB/RB yerine L1/R1, LT/RT yerine L2/R2 kullan. Start, **Options** tuşuna karşılık gelir. Back için **Share** veya **Create** kullan. Sixaxis ve DualShock 3’te bu iki tuşun adı **Start** ve **Select**.

Otomatik seçimde LfsPad önce bağlı XInput kollarına bakar. İstediğin kolu seçmek için ayarlardaki **Kontrolcü** satırını kullan. F710’un arkasındaki anahtar **X** konumunda olmalı. PS3 kolunu Sony’nin `sixaxis.sys` sürücüsüyle kullanıyorsan `LfsPad.ini` dosyasında `[Input]` bölümüne `PlayStation3SonyDriver=1` yazıp oyunu yeniden aç. [SDL’nin PS3 sürücü notu](https://wiki.libsdl.org/SDL3/SDL_HINT_JOYSTICK_HIDAPI_PS3_SIXAXIS_DRIVER)

## Menü kısayolları

Örneğin garajda **Back**’i tutup **sağ** yöne bas. Çerçeve **Görüntüleyici** düğmesine gider. Back’i bırakıp **A**’ya bastığında görüntüleyici açılır. Bir kısayol soluk görünüyorsa o düğme bulunduğun ekranda kullanılamıyor.

| Back’i tuttuğun ekran | ↑ | ↓ | ← | → |
|---|---|---|---|---|
| Ana menü | Tek oyunculu | Seçenekler | Tekrarlar | Çok oyunculu |
| Tek oyunculu hazırlık | Garaj | Yürü | Pist | Sürücü |
| Garaj | Ayar listesi | Tamam | Renkler | Görüntüleyici |
| Seçenekler | Kontroller | Tamam | Ekran | Grafik |
| Durdurma menüsü | Devam et | Pit | Seçenekler | Tekrarlamayı göster |

**Bir yönü değiştirmek için** LT ve RT’yi tutup sağ sütundan **Menü kısayolları** düğmesini A ile aç. D-pad yukarı/aşağı ile satırı seç, sol/sağ ile değiştir. Örneğin garajda sağ yöne **Kaplama seç** atayabilirsin. Böylece **Renkler** sekmesindeyken Back + sağ seni o düğmeye götürür. Ana menüde **Eğitim** de seçenekler arasında.

Bir hedefi başka bir yöne verirsen iki kısayol yer değiştirir. Bir yönü boş bırakmak için **Kapalı**’yı seç. **X**, seçili menünün dört yönünü ilk hâline getirir. Bitirince **A** ile ayarlara dön ve **Kaydet** ile sakla. **B**, açık ekrandaki değişiklikleri iptal eder.

Ana menüde ve durdurma menüsünde bir yöne **Eksenler / FF** atayabilirsin. Yönü seçip A’ya bastığında oyun doğrudan pedal eksenlerinin ayarına gider. Garajda **Kaplama listesi** hedefini seçersen A, bulunduğun sekmeden kaplama listesini açar. Kaplama seçmek için LFS’de düzenlenebilir bir renk kullan.

**KISAYOLLAR VE SÜRÜM → Kısayol kullanımı** satırında **Art arda bas**’ı seçip kaydedebilirsin. Back’e basıp bırak, yönü seç ve A’ya bas. Panel açıkken Back’e tekrar basmak veya B’ye basmak seçimi iptal eder. Back’i bir D-pad yönüne atadıysan sol analogla dört yönü de seçebilirsin.

## Tuşları değiştirmek

Menüde **LT + RT**’yi yaklaşık yarım saniye basılı tut ve sağ sütundan **Tuş atamaları**’nı aç. Değiştirmek istediğin görevin üzerine gelip **A** veya **X**’e bas (ya da fareyle **Ata**’yı tıkla). Tuşları bırak, sonra kullanmak istediğin tuşa bas. Vazgeçersen iki tetiğe birlikte bas. Tuşları D-pad sol/sağ ya da `<`/`>` oklarıyla da seçebilirsin. Sağdaki **Varsayılanlara dön** ile eşlemeleri sıfırlayabilir, **Geri** (veya **B**) ile ana ayarlara dönebilirsin.

Dokuz menü görevine A, B, X, Y, LB, RB, Start, Back, R3, L3 veya dört D-pad yönünden birini atayabilirsin. Menüde bu yön bir eyleme ayrıldığında gezinmek için sol analogu kullan. Seçtiğin tuş başka bir görevdeyse iki görev tuş değiştirir. Ana ayarlar ekranında **Kaydet** değişiklikleri yazar, **B** veya **Vazgeç** iptal eder. Kontrolcü seçimini kaydetmek için seçtiğin kolun bağlı olması gerekir.

**Sürüş tuşları** için LFS’nin kendi **Seçenekler → Kontroller → Tuş takımı 1 / 2** ekranına git. Atamak istediğin işlevin kontrolcü tuşu kutusunu seç, açan tuşu bırak ve istediğin D-pad yönüne bas. Atama sırasında D-pad girdisini LFS alır.

## Garaj, listeler ve yazı alanları

- **Garajda** LB/RB ile sekme değiştir. Ayar, renk ve kaplama listelerinde D-pad yukarı/aşağı ile satıra gel, A ile uygula. Listenin başında veya sonunda yönü basılı tutarak kaydırabilirsin.
- **Renkler** sekmesinde kırmızı, yeşil, mavi veya parlaklık çubuğunu seçip A’ya bas. Sol/sağ ile değeri değiştir. A veya B ile çubuktan çık. Kendi rengini oluşturmak için LFS’de **Yeni renkler**’i seç. Diğer menülerdeki kaydırıcılar da aynı şekilde çalışır.
- **Görüntüleyici**’de sağ analogla aracı çevir. LT uzaklaştırır, RT yakınlaştırır. B’ye bastığında garaja, aynı düğmeye dönersin. Alt+Tab yaptıysan veya kolun bağlantısı kesildiyse dönünce analogu ve tetikleri bırakıp tekrar kullan.
- **Tekrar, sunucu ve mod araç listelerinde** yukarı/aşağı basılı tuttukça daha hızlı ilerlersin. LB/RB ile sayfa atlayabilirsin. Aynı oturumda listeye döndüğünde son baktığın satır hâlâ varsa oradan devam edersin.
- **Yazı alanında** klavye kendiliğinden açılmazsa Y’ye bas. Türkçe harfleri, rakamları ve € ile £ dahil sembolleri kullanabilirsin. Yazdıklarını oyunun kendi alanında görürsün. Parolayı LFS gizler.
- **RFS’de** LFS’nin Seçenekler menüsündeyken LB + RB ile RFS imlecine geç. Sağ analogla **RFS** sekmesine gel ve A ile aç. A’yı basılı tutarak sürükle, D-pad yukarı/aşağı ile kaydır. B ile imleci kapat.

## Sürüş ve tekrarlar

**Gaz ile fren.** LFS’de **Seçenekler → Kontroller** ekranında gaz ve fren eksenlerini **ayrı** seç. **Eksenler / FF** sayfasında **Gaz**’a **Kaydırıcı 0 (RT)**, **Fren**’e **Kaydırıcı 1 (LT)** ata. İkisinin yönünü de **düz** yap. İki tetiği birlikte sıkarak göstergeleri kontrol edebilirsin. Bu kaydırıcılar için LfsPad’in tek bir etkin kolu oyundaki DirectInput cihazıyla eşleştirebilmesi gerekir. Oyunun kendi eksenlerine dönmek istersen önce LFS’de gaz ve fren atamalarını değiştir. Sonra `LfsPad.ini` içindeki `[Input]` bölümüne `SplitTriggers=0` yazıp oyunu yeniden aç.

**Yarış sırasında** üç hızlı yolun vardır:

- **Doğrudan D-pad (sinyal ve farlar):** Varsayılan olarak pistte `←` Sol sinyal (`7`), `→` Sağ sinyal (`8`), `↓` Dörtlüler (`9`), `↑` Ön farlar (`3`) açıp kapatır.
- **Kısayol + D-pad:** `Back`’i (veya hızlı menü tuşunu) basılı tutarken `↑` Far modlarını döndürür, `↓` Kısa/Uzun far değiştirir, `←` Ön sis farlarını, `→` Arka sis farını açıp kapatır.
- **Hızlı işlem merkezi (`Back` + `LB/RB`):** `Back`’i kısa süre (0,28 sn) tutunca açılan panelde sağ analogla **Kamera (`↑`)**, **Ayna (`←`)** veya **Pit bilgisi (`→`)** seçip `Back`’i bırakabilir ya da **LB/RB** ile **Işıklar**, **Görüş / HUD**, **Yarış** ve **Mesajlar (F1–F8)** sekmelerine geçip oyundaki tüm **50 LFS klavye kısayoluna** (`F9` lastik sıcaklığı, `F10` hasar, `F11` canlı ayarlar, `F12` pit, `N` sürücü adları, `4` yarış hattı, `Shift+F` HUD, `Shift+L` süspansiyon, `Shift+H/G/N/P` vb.) basıp **A** ile uygulayabilirsin (**B** paneli kapatır).

Ayarlarda **SÜRÜŞ → Sürüş kısayolları** satırından modu (**D-pad + kısayol**, **Yalnızca kısayol**, **Kapalı**), sağ sütundaki **Sürüş kısayolları** düğmesinden ise 8 D-pad / kısayol yuvasını istediğin gibi değiştirebilirsin. D-pad’i LFS’nin kendi Kontroller ekranında kullandıysan modu **Yalnızca kısayol** yapabilirsin. Tek XInput koluyla sürerken seçili kısayol tuşu ve etkin D-pad yuvaları LFS’ye çift girdi olarak gitmez. PlayStation’da bu özellik düğme sırası tanınan Sony kollarında çalışır.

**Durdurma menüsünde** seçim yaparken XInput kolunun düğmeleri ve analogları sürüşü etkilemez. Piste dönünce analogları hemen kullanabilirsin. Basılı tuttuğun menü tuşlarını önce bırak. **Yarışı bitir** için onay tuşunu çubuk dolana kadar tut (yaklaşık 0,7 saniye). Erken bırakır veya imleci düğmeden çekersen yarış sürer. **Devam et** için bir kez basman yeterli.

**Kolun bağlantısı kesilirse** Windows bunu bildirdiğinde tek oyunculu yarış duraklar. Yeniden bağlanıp ekrandaki **Devam et** seçimini onayla. Oyunu önceden P ile duraklattıysan P ile devam et. Çevrimiçi yarış bağlantı uyarısıyla birlikte sürer.

**Tekrar izlerken** A duraklatır veya devam ettirir. LT beş saniye geri, RT beş saniye ileri sarar. Bir adım daha sarmak için tetiği bırakıp yeniden bas. B veya Start tekrar menüsünü açar.

## Direksiyon ve debriyaj

**LT + RT → SÜRÜŞ → Direksiyon yardımı** satırında **Dengeli**, **Güçlü** veya **Kapalı** seçip **Kaydet** ile onayla. Varsayılan **Dengeli**, park ve geri manevralarda tam dönüşe izin verir. Hızlı giderken küçük analog hareketlerin korunur. Ön lastiklerin yana kaymaya başladığı virajlarda büyük hareketler yumuşatılır. **Güçlü** daha fazla yardım verir.

LfsPad, analogu iki yöne çevirdiğinde oyunun bildirdiği direksiyon açısından eksen yönünü doğrular. Direksiyon açısı bilgisi yoksa bunu virajlarda aracın dönüşünden öğrenir. Araç belirgin şekilde yanlarsa karşı direksiyon yardımı kayma azaldıkça geri çekilir. Analogu kaymayı toparlayan yöne doğru güçlü biçimde çevirdiğinde direksiyon aralığı yeniden açılır.

**Direksiyon eğrisi** aynı bölümde ayrı bir ayardır. **Yumuşak** ve **Çok yumuşak**, sol analogun merkezindeki küçük hareketleri azaltır. İki ayar birlikte kullanılabilir ve oyuncu profiline kaydedilir. Direksiyon için sol analogun yatay eksenini kullanan tek bir kontrolcü bağlıyken sürüşte devreye girerler.

Piste çıkıp durdurma menüsünü aç. **LT + RT** ile ayarları açıp sağ sütundan **Otomatik debriyaj** düğmesini seç. LfsPad, **Seçenekler → Sürücü** ekranında oyunun debriyaj düğmesine odaklanır. **A** ile ayarı aç veya kapat. Sıralı vites modunda vitesi sen değiştirirsin. LFS bu seçeneği uygun araç ve vites modunda gösterir.

## Titreşim

**LT + RT** ayarlarında sağ sütundan **Kontrolcümü test et** ekranını açtığında oyun sırayla dört D-pad yönünü, LT ve RT’yi ayrı ayrı denetler. İki tetik değeri ekranda yüzde olarak görünür. Her titreşim adımında A kısa bir titreşim gönderir. Ardından A ile hissettiğini, X ile hissetmediğini işaretle. Komut sürücüye ulaşamazsa sonucu ekranda görürsün. X ile bir adımı atlayabilir, B ile ayarlara dönebilirsin.

LfsPad ayarlarında **SÜRÜŞ → Sürüş titreşimi** satırına geç. Sol/sağ ile veya kaydırıcıyla şiddeti ayarla, X (veya sağdaki **Titreşimi dene**) ile dene, **Kaydet** ile sakla. İlk kurulumda şiddet %50’dir. Kapatmak için %0’ı seç. F710’da kolun üzerindeki titreşim düğmesini de aç. Testten sonra sürücünün titreşim komutunu kabul edip etmediğini sağ üst bilgi sütununda görebilirsin.

Birden fazla kol bağlıysa **Otomatik** mod sürüş girdisi veren kolu izler. Tuşları bırakınca titreşim son kullanılan kolda kalır. **Kontrolcü** satırından sabit bir kaynak da seçebilirsin. XInput ve SDL gamepad titreşimi desteklenir. Tuş eşlemesi bulunmayan tek bir DirectInput gamepad’i, sürücüsü izin veriyorsa sürüş titreşimini alabilir. PlayStation kollarında titreşim için USB kullan. Bluetooth bağlantısı LFS’nin okuyabildiği giriş modunda çalışır.

Titreşim motor devrine, vites değişimlerine, kaymaya ve darbelere tepki verir. Kokpit ve özel kamerada OutSim, tekerlek ve süspansiyon verisini de sağlar. Takip kamerasında veya OutSim verisi kesildiğinde mod InSim’den gelen sürüş verisini kullanır. Oyunu duraklattığında, tekrar izlerken, başka araca geçtiğinde, Alt+Tab yaptığında veya kolun bağlantısı kesildiğinde titreşim durur.

OutSim’i kendin ayarlıyorsan `cfg.txt` içinde `OutSim Mode` için 1 veya 2, geçerli bir IP ve port, düşük bir `OutSim Delay` (örneğin 1) ve `OutSim Opts 1ff` kullan. Ayarlardaki X ile titreşim denemesi, oyun sürüş verisi göndermediğinde de çalışır.

## Kolun gönderdiği girdiyi görmek

**LT + RT** ile ayarları aç. **Canlı giriş göstergesi**’ni açıp A ile kaydet. Sol alt köşede kolun direksiyonu, tetikleri ve tuşları, sağ alt köşede LFS’nin okuduğu değerler görünür. Simgelerin arkasında kutu bulunmaz. Ayrı gaz ve fren eksenleri yoksa **Ortak Z** görünür. Turuncu çerçeveli bir tuşa bastığında LfsPad o basışı oyuna iletmez. Birden çok cihaz bağlıysa veya oyun henüz veri okumadıysa sağ sütunda bunu belirten bir mesaj görürsün. Göstergeyi aynı ayardan kapatabilirsin. [XInput ve DirectInput eşlemesi](https://learn.microsoft.com/en-us/windows/win32/xinput/directinput-and-xusb-devices)

## Sürüş kısayolları ve Hızlı Menü (pistte)

Pistte klavyeye uzanmadan **50 LFS sürüş komutunu** üç yolla tetikleyebilirsin:

- **Doğrudan D-pad:** Varsayılan olarak `←/→` sol/sağ sinyal (`/press 7`/`/press 8`), `↓` dörtlü (`/press 9`) ve `↑` kısa far (`/light head low_off`) olarak çalışır. Sinyal veya dörtlü aktifken aynı tuşa tekrar bastığında `/press 0` ile kapanır.
- **Hızlı tuş + D-pad kombinasyonu:** `Back` (veya seçili Hızlı işlem tuşu) + `D-pad` ile far modu, selektör, ön/arka sis gibi ek atamaları anında çalıştırırsın.
- **Kilitlenebilir 5 sekmeli Hızlı Menü (`Back` basılı tut + `LB/RB`):** `Back` tuşunu ~0.28 sn tutunca sağ analogla **Kamera (`↑`)**, **Ayna (`←`)** veya **Pit bilgisi (`→`)** seçilir. `LB` / `RB` ile **Işıklar, Görüş, Yarış veya Mesajlar (F1–F8)** sekmelerinden birine geçtiğinde panel kilitli açık kalır; `Back` tuşunu bırakıp tek elle `D-pad` + `A` ile komut çalıştırabilir, `B` veya `Back` ile kapatabilirsin.
- **`2x` onay koruması ve canlı ışık durumu:** `Pite dön`, `İzleyiciye geç`, `Aracı sıfırla`, `Yeniden başlat oyu` ve `Tekrarı izle` gibi kritik komutlar yanlışlıkla basmaya karşı **2 saniye içinde 2 kez onay** gerektirir. Işıklar ve Yarış sekmelerinde o an açık olan sinyal/far/pit hız sınırlayıcı için yeşil durum noktası görünür.
- **Ayar düzenleme:** Sağ sütundaki **Sürüş kısayolları** sayfasında 8 yuvayı özelleştirebilir, `X` tuşuyla kategoriler arasında hızla atlayabilirsin.

## Pedal eğrileri, Soft-ABS ve donanım özellikleri

Ayarların sağ sütunundaki **Pedal ve donanım** sayfasından şu özellikleri profil bazlı ayarlayabilir veya **Hazır Şablonlar** (*Yol / GT, Formula, Drift, Ham*) ile tek tıkla uygulayabilirsin:

- **Gaz ve fren eğrileri + Tetik ölü bölgesi (`0–15%`):** **Yumuşak** ve **Kademeli** eğriler, kısa gamepad tetiklerinde gaz modülasyonu ve frenaj hassasiyetini artırır.
- **Fren kilidi desteği (`Soft-ABS`):** `OutSim` ön tekerlek kilitleme verisi okunduğunda fren çıkışını yumuşakça modüle ederek teker kilidini azaltır *(Pedal eğrileri ve Soft-ABS için `SplitTriggers=1` açık olmalıdır)*.
- **Tetik titreşimi ve RGB LED:** USB DualSense adaptif tetikleri, `Windows.Gaming.Input` destekli Xbox One/Series Impulse Triggers tetik titreşimi ve devir/pit/ABS renkli ışık çubuğu desteklenir *(DualSense / DS4 Bluetooth bağlantısında LFS DirectInput uyumluluğu için gelişmiş raporlar kapalı kaldığından adaptif tetik, LED ve jiroskop için USB kablosu gerekir)*.
- **Jiroskop direksiyon:** Destekleyen kontrolcülerde (USB) açısal hız ile hassas direksiyon katkısı ekler (`L3` ile sıfırlanır; Hızlı menü `L3`’teyse `R3`’e geçer).

## Geliştirme kısayolları

`LfsPad.log` yükleme zincirini, sürüm denetimini, XInput bağlantısını ve etkinleştirilen öğeleri içerir. Parola ve yazılan metin kaydedilmez.

`LfsPad.ini` içinde `Diagnostics=1` yalnızca geliştirme doğrulaması içindir. **Ctrl+Shift** basılıyken üst sayı sırasındaki 1/2/3/4 yukarı/aşağı/sol/sağ, 5 ayarlar, 6 sonraki öğe, 7 onay, 8 klavye, 9 geri, M Start, H/N önceki/sonraki sekme yolunu çalıştırır. F tuşları ve Ctrl+Shift+0 sistem kısayollarıyla çakıştığı için kullanılmaz. Eylem, değiştirici tuşlar bırakılınca yürütülür. Bunlar aynı gezinme/etkinleştirme kodunu kullanır. Tanılama kapalıyken mod eylemi üretmezler. Tanılama, fiziksel kontrolcü testinin yerine geçmez.

Tekrarda **Ctrl+Shift+U/I** geri/ileri sarar. Yarışta **Ctrl+Shift+J** hızlı menüyü açar. Menüde 1/3/4 yönü seçer, 7 uygular, 9 iptal eder. Bu tuşlar da Ctrl+Shift gerektirir. **Yarışı bitir** hedefindeyken **Ctrl+Shift+7** kısa basışı ve **Ctrl+Shift+K** basılı onayı sınar.

Sürüş ekranında **Ctrl+Shift+6** etkin kontrolcünün koptuğunu simüle eder. Aynı kısayola tekrar basmak yeniden bağlanmayı simüle eder. **Ctrl+Shift+7** ise **Devam et** onayını sınar.

Kontrolcü ayarlarında **Ctrl+Shift+Q** seçili tuş eşlemesi için doğrudan atamayı başlatır. Atama beklerken 7, 9, M ve Q sırasıyla A, B, Start ve X tuşlarını sınar. 3 bekleyen atamayı iptal eder.

Garaj görüntüleyicisinde **Ctrl+Shift+T** kısa bir sağ analog hareketi üretir. **Ctrl+Shift+U/I** uzaklaştırma ve yakınlaştırma yolunu sınar.

**Ctrl+Shift+G** desteklenen ekranlarda kısayol panelini açar veya kapatır. Panel açıkken **Ctrl+Shift+1/2/3/4** odağı kısayol hedeflerine taşır.

Otomatik kontroller:

```powershell
ctest --test-dir build --output-on-failure
# LFS kapalıyken; gerçek EXE yalnız geçici test klasörüne kopyalanır:
./tests/install_tests.ps1 -VerifiedGameExe C:\LFS\LFS.exe
```

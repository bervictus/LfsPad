# LfsPad tuş rehberi

[Ana Sayfa](README.md) | [EN](CONTROLS.md) | **TR** | [DE](docs/i18n/CONTROLS.de.md) | [FR](docs/i18n/CONTROLS.fr.md) | [ES](docs/i18n/CONTROLS.es.md) | [PT-BR](docs/i18n/CONTROLS.pt-BR.md) | [PL](docs/i18n/CONTROLS.pl.md) | [RU](docs/i18n/CONTROLS.ru.md)

**Seçenekler -> Kontroller -> Gamepad** sekmesinde ayarlar **LB/RB** ile gezilen dört sekmede toplanır: **Genel & Titreşim**, **Sürüş & Pedallar**, **Kısayollar** ve **Menü Tuşları**. Sağdaki bilgi paneli odaktaki ayarın açıklamasını, bağlantı durumunu ve kısa yol düğmelerini (**X**: titreşimi dene / kategori atla / tuş yakala, **Y**: varsayılanlara dön) gösterir. Telemetri göstergesi ve kontrolcü simgeleri **Seçenekler -> Görünüm** altında, güncelleme denetimi ve **Dil** seçici (**Otomatik**, EN, TR, DE, FR, ES, PT-BR, PL, RU) **Seçenekler -> Diğer** altındadır. Varsayılan `Language=auto` ayarı LFS'nin arayüz dilini izler; sanal klavye de etkin dile göre düzenlenir (Türkçe Q, QWERTY, QWERTZ, AZERTY, ES/PT aksanlı QWERTY, PL QWERTY ve Rusça ЙЦУКЕН). Değişiklikler anında `LfsPad.ini` dosyasına yazılır (kaydırıcılar kısa bir beklemeden sonra).

**Kontrolcü simgeleri** (**Seçenekler -> Görünüm**), köşelerdeki normal tuş ipuçlarını açıp kapatır. Kapalıyken atama ve onay gibi yönlendirmeler düz yazıyla görünür.

LFS'nin sürüş tuşlarını yine oyunun kendi **Seçenekler -> Kontroller** sekmelerinden ayarlayabilirsiniz.

## Menüde hangi tuş ne işe yarar?

| Yapmak istediğiniz | Varsayılan tuş |
|---|---|
| Düğmeler arasında dolaşma | D-pad veya sol analog |
| Seç / geri dön | A / B |
| Sekme veya liste sayfası | LB / RB (sekmeler ve listeler), listelerde hızlı sayfa için LT / RT |
| Kaydırıcı (slider) ayarlama | Sol / Sağ (1x), hızlı adım için LT / RT (4x) |
| Oyun menüsü / birincil onay | Start (Pist, Garaj ve Sunucu alt ekranlarında doğrudan Tamam / Yürü) |
| LfsPad ayarları | Seçenekler -> Kontroller -> Gamepad |
| İmleç modu | Sağ analoğu oynat (D-pad / sol analog odak moduna döner) veya R3 (kilitle / kapat) |
| İmleç kullanımı | Sağ analogla hareket et (düğme üstünde yavaşlar). A ile tıkla, X ile sağ tıkla. Sürüklemek için A'yı tut. D-pad veya LT/RT sayfayı kaydırır. |
| Klavye / fareye geçiş | Fareyi oynatınca veya klavyeye basınca gamepad menü katmanı gizlenir; kola dokununca farenin altındaki düğmeden devam eder (sürüş etkilenmez). |
| Yazı yazma / hızlı arama | Modlar ve Sunucular'da Y doğrudan Ara kutusuna atlar. Diğer alanlarda Y klavyeyi açar veya büyük/küçük harf değiştirir, X siler, Start onaylar. |

Standart metin pencerelerinde (sürücü adı, plaka, ayar/tekrar kaydetme, kilit açma, sunucu IP/şifre), sohbette (`T`), Modlar ekranındaki **Ara / Yazar** ve Sunucular ekranındaki **Ara** alanlarında klavye kendiliğinden açılır. Alttaki kutuları kapatmamak için alanın üstünde konumlanır. **Tamam** (veya **Start**) yazıyı uygular, **B** kapatır. Tuşlara fareyle de tıklayabilirsiniz.

**PlayStation'da** A, B, X ve Y sırasıyla **Çarpı, Daire, Kare ve Üçgen** tuşlarıdır. LB/RB yerine L1/R1, LT/RT yerine L2/R2 kullanılır. Start **Options**, Back ise **Share** veya **Create** tuşudur (Sixaxis ve DualShock 3'te **Start** ve **Select**).

Otomatik seçimde LfsPad önce bağlı XInput kollarına bakar. İstediğiniz kolu **Genel & Titreşim -> Kontrolcü** satırından sabitleyebilirsiniz.

## Tuşları değiştirme

**LB/RB** ile **Menü Tuşları** sekmesine geçin. Değiştirmek istediğiniz görevin üzerine gelip **A** veya **X**'e basın (ya da **Ata**'ya tıklayın), tüm tuşları bırakın ve yeni tuşa basın. Vazgeçmek için iki tetiğe birlikte basabilirsiniz. Tuşları D-pad sol/sağ veya `<`/`>` oklarıyla da seçebilirsiniz. **Y** (ya da sağdaki **Varsayılanlara dön**) atamaları sıfırlar, **B** sekmeden çıkar.

Sekiz menü görevine A, B, X, Y, LB, RB, Start, Back, R3, L3 veya dört D-pad yönünden biri atanabilir. Bir D-pad yönünü eyleme atarsanız menüde sol analogla dolaşın. Seçtiğiniz tuş başka görevdeyse ikisi yer değiştirir.

**Sürüş tuşları** için LFS'nin **Seçenekler -> Kontroller -> Tuş takımı 1 / 2** ekranına gidin. İşlevin kontrolcü kutusunu seçin, açan tuşu bırakın ve istediğiniz D-pad yönüne basın.

## Garaj, listeler ve yazı alanları

- Garajda LB/RB ile sekme değiştirin. Ayar, renk ve kaplama listelerinde yukarı/aşağı ile satıra gelip A'ya basın. Listenin başında veya sonunda yönü basılı tutarak kaydırabilirsiniz.
- Renkler sekmesinde kırmızı, yeşil, mavi ve parlaklık çubuklarını Sol/Sağ (1x) veya LT/RT (4x) ile doğrudan değiştirin. Kendi renginizi oluşturmak için **Yeni renkler**'i seçin.
- Görüntüleyicide sağ analogla aracı çevirin, LT ile uzaklaştırıp RT ile yakınlaştırın, B ile garaja dönün. Alt+Tab yaptıysanız veya kol bağlantısı kesildiyse dönünce analogu ve tetikleri bırakıp devam edin.
- Tekrar, sunucu ve mod araç listelerinde yukarı/aşağı basılı tutunca daha hızlı kayar. LB/RB sayfa atlar.
- Yazı alanında klavye kendiliğinden açılmazsa Y'ye basın. Türkçe harfleri, rakamları ve sembolleri (`€`, `£` dahil) kullanabilirsiniz. Parolaları LFS gizli tutar.

## Sürüş ve tekrarlar

**Gaz ve fren.** LFS **Seçenekler -> Kontroller** ekranında gaz ve fren eksenlerini **ayrı** seçin. **Eksenler / FF** sekmesinde **Gaz** için **Kaydırıcı 0 (RT)**, **Fren** için **Kaydırıcı 1 (LT)** atayın ve ikisini de **düz** yapın. Bunun için LfsPad'in tek bir etkin kolu DirectInput aygıtıyla eşleştirebilmesi gerekir. Oyunun kendi eksenlerine dönmek isterseniz önce LFS'deki atamaları değiştirin, sonra `LfsPad.ini` `[Input]` altına `SplitTriggers=0` yazıp oyunu yeniden başlatın.

**Durdurma menüsünde** seçim yaparken XInput kolunun tuşları ve analogları sürüşe gitmez. Piste dönmeden önce basılı menü tuşlarını bırakın. **Yarışı bitir** için onay tuşunu çubuk dolana kadar (yaklaşık 0,7 saniye) tutun; erken bırakırsanız yarış devam eder. **Devam et** için tek basış yeter.

**Kolun bağlantısı kesilirse** Windows bunu bildirdiğinde tek oyunculu yarış duraklar. Yeniden bağlayıp **Devam et**'i onaylayın. Oyunu daha önce P ile duraklattıysanız P ile devam edin. Çevrimiçi yarış uyarı göstererek sürer.

**Tekrar izlerken** A duraklatır veya oynatır. LT beş saniye geri, RT beş saniye ileri sarar. B veya Start tekrar menüsünü açar.

## Direksiyon yardımı ve eğrisi

**Sürüş & Pedallar -> Direksiyon yardımı** satırında **Dengeli**, **Güçlü**, **Drift** veya **Kapalı** seçebilirsiniz. Varsayılan **Dengeli** park ve geri manevralarda tam dönüşü korur, yüksek hızda küçük hareketleri yumuşatmadan geçirir ve ön lastikler kaymaya başladığında büyük hareketleri dengeler. **Güçlü** daha fazla yardım eder; **Drift** yanlama sırasında karşı direksiyon aralığını genişletir.

LfsPad, analog hareketini oyunun bildirdiği direksiyon açısıyla karşılaştırarak eksen yönünü doğrular; açı bilgisi yoksa bunu virajlarda öğrenir. Araç düzelirken karşı direksiyon azalır; analogu kaymayı toparlayan yöne güçlü çevirirseniz dönüş aralığı yeniden açılır.

**Direksiyon eğrisi** ayrı bir ayardır. **Yumuşak** ve **Çok yumuşak** merkezdeki küçük hareketleri azaltır. İki ayar birlikte kullanılabilir.

## Titreşim

**Genel & Titreşim -> Sürüş titreşimi** satırında Sol/Sağ veya kaydırıcıyla şiddeti ayarlayın, **X** (ya da sağdaki **Titreşimi dene**) ile deneyin. Varsayılan değer %50'dir, %0 kapatır. Test sonucu sağdaki durum satırında görünür.

Birden fazla kol bağlıysa **Otomatik** mod sürüş girdisi veren kolu izler. Sabit bir kol seçmek için **Kontrolcü** satırını kullanın. XInput ve SDL gamepad titreşimi desteklenir; eşlemesi olmayan tek bir DirectInput kolu da sürücüsü izin veriyorsa titreşim alabilir. PlayStation kollarında titreşim için USB kullanın.

Titreşim motor devrine, viteslere, kaymaya ve darbelere tepki verir. OutSim açıkken tekerlek ve süspansiyon verisi de kullanılır; OutSim kapalıysa veya takip kamerasındaysanız InSim verisi devreye girer. Duraklatmada, tekrarda, başka araca geçince, Alt+Tab yapınca veya kol kopunca titreşim durur.

Kurulum aracı `cfg.txt` içinde `OutSim Mode 0` bulursa otomatik olarak `OutSim Mode 2`, `Delay 1`, `IP 127.0.0.1`, `Port 30001` ve `Opts 1ff` ayarlarını açar (özel OutSim ayarlarınıza dokunmaz).

## Telemetri göstergesi

**Seçenekler -> Görünüm** içindeki **Telemetri göstergesi** ayarını **Açık** yapın. Pistte devir çubuğunu, vitesi (`R/N/1..7`), direksiyon yardımı/karşı direksiyon çubuğunu, ön teker kilitlenme uyarısını ve `PIT`/`ABS` etiketlerini gösterir.

## Sürüş kısayolları ve Hızlı Menü (pistte)

Pistte klavyeye uzanmadan **38 LFS komutunu** (`F9`-`F12`, `Shift+F`, `Ctrl+Tab`, `Shift+G`, `Ctrl+S`, sohbet, park/ek ışık, oylamalar ve fazlası) üç yolla kullanabilirsiniz:

- Doğrudan D-pad: varsayılan olarak `Sol`/`Sağ` sinyal (`/press 7`/`/press 8`), `Aşağı` dörtlü (`/press 9`) ve `Yukarı` kısa far (`/light head low_off`). Sinyal veya dörtlü açıkken tekrar basınca `/press 0` ile kapanır.
- Hızlı tuş + D-pad: **Kısayollar -> Hızlı işlem menüsü** satırından tetik tuşunu (`Kapalı, Back, L3, R3, A, B, X, Y, LB, RB`) seçin. Seçili tuş + `D-pad` selektör, kısa/uzun far ve ön/arka sis komutlarını çalıştırır.
- 4 sekmeli Hızlı Menü: `Back` tuşunu basılı tutup `D-pad` basarsanız kısayol hemen çalışır. Kısa basıp bırakırsanız (veya 0,35 sn tutarsanız) Hızlı Menü kilitli açılır. İlk sekme **Sık Kullanılan** (Kamera, Ayna, Pit bilgisi, Farlar, Dörtlüler, Kontak, Pit sınırlayıcı, Oto/Manuel vites). **LB/RB** ile **Işıklar**, **Görüş / HUD** ve **Yarış ve Pit** sekmelerine geçin, `D-pad` veya sağ analogla seçip `A` ile çalıştırın, `B` veya `Back` ile kapatın.

**Kısayollar -> İkincil tuş katmanı** (`LB`, `RB`, `L3`, `R3`, `Back`), LFS **Seçenekler -> Kontroller -> Tuş takımı 1/2** ekranında tüm kontroller için 16 ek kombinasyon (`Mod + A/B/X/Y/LB/RB/L3/R3/D-pad/Sağ analog`) açar. Önceden basılı tutulan tuşlar (örneğin debriyaj) kesilmez. Hızlı işlem menüsüyle farklı bir tuş seçmeniz önerilir.

**Uzun basış katmanı** (`Kapalı`, `A / B / X / Y` veya `Tüm tuşlar`) seçili tuşlarda kısa basışı olduğu gibi bırakır, `0,32 sn` basılı tutmayı LFS Kontroller'de ayrı bir `Hold+...` tuşuna dönüştürür.

`Pite dön`, `İzleyiciye geç`, `Aracı sıfırla` ve oylama komutları yanlışlıkla basmaya karşı **2 saniye içinde ikinci onay** ister. Işıklar ve Yarış sekmelerinde açık olan sinyal, far, park ve pit hız sınırlayıcının yanında yeşil nokta görünür.

8 kısayol yuvasını **Kısayollar** sekmesinde düzenleyebilir, `X` ile kategoriler arasında atlayabilirsiniz. D-pad'i LFS'de başka işe atadıysanız **Sürüş kısayolları** satırını **Yalnızca kısayol** yapın.

## Sürüş hissi ve donanım ayarları

**Sürüş & Pedallar** sekmesinde **Hazır şablon** satırından *Yol / GT*, *Formula*, *Drift* veya *Ham (Saf)* seçebilir ya da ayarları tek tek değiştirebilirsiniz:

- **Direksiyon ölü bölgesi (`0-25%`), Gaz/Fren eğrileri ve Tetik ölü bölgesi (`0-15%`):** **Yumuşak** ve **Kademeli** eğriler kısa gamepad tetiklerinde gaz ve fren kontrolünü yumuşatır.
- **Fren kilidi desteği (Soft-ABS):** `OutSim` verisinde ön teker kilitlenmesi görüldüğünde fren çıkışını yumuşatır (pedal eğrileri ve Soft-ABS için `SplitTriggers=1` gerekir).
- **Titreşim profili, Tetik titreşimi ve Kontrolcü LED** ayarları **Genel & Titreşim** sekmesindedir. DualSense ve DS4'te adaptif tetik ve LED için USB kablosu gerekir; Bluetooth bağlantısında LFS DirectInput uyumluluğu için gelişmiş raporlar kapalı tutulur.

## Geliştirme kısayolları

`LfsPad.log` yükleme zincirini, sürüm denetimini, XInput bağlantısını ve etkinleştirilen öğeleri yazar; parola ve yazılan metinleri kaydetmez.

`LfsPad.ini` içindeki `Diagnostics=1` yalnızca geliştirme testleri içindir. **Ctrl+Shift** basılıyken üst sayı sırasındaki 1/2/3/4 yönleri, 6 sonraki öğeyi, 7 onayı, 8 klavyeyi, 9 geriyi, M Start'ı, H/N önceki/sonraki sekmeyi çalıştırır. Eylem, değiştirici tuşlar bırakılınca işlenir. Tanılama kapalıyken bu kısayollar hiçbir işlem yapmaz.

Tekrarda **Ctrl+Shift+U/I** geri/ileri sarar. Yarışta **Ctrl+Shift+J** hızlı menüyü açar. Sürüşte **Ctrl+Shift+6** bağlantı kopmasını ve geri bağlanmayı simüle eder. Ayarlarda **Ctrl+Shift+Q** tuş atamasını başlatır. Garaj görüntüleyicisinde **Ctrl+Shift+T** sağ analog hareketi, **U/I** yakınlaştırma/uzaklaştırma dener.

Otomatik testler:

```powershell
ctest --test-dir build --output-on-failure
# LFS kapalıyken; gerçek EXE yalnızca geçici test klasörüne kopyalanır:
./tests/install_tests.ps1 -VerifiedGameExe C:\LFS\LFS.exe
```

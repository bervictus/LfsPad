# LfsPad

**Türkçe** · [English](README.en.md)

LfsPad ile Live for Speed’de tek oyunculu bir yarış açabilir, garajda arabanı ayarlayıp piste dönebilirsin. Menüleri kontrolcüyle kullanırsın. Mod oyunla birlikte açılır.

0.3.0’daki **Direksiyon yardımı**, LFS’nin dengeli klavye sürüşünden esinleniyor. Park ederken tam dönüşü koruyor ve araç kaymaya başladığında karşı direksiyon desteği veriyor. Analogla yaptığın güçlü düzeltmelerde dönüş aralığı yeniden açılıyor. [Kontrolcü rehberi](KONTROLLER.md)

## Kurulum ve kaldırma

1. LFS’yi kapat ve kullanacağın sürümün `-rfs-setup.exe` kurucusunu aç. Yayınlanan paketleri [sürümler sayfasında](https://github.com/bervictus/LfsPad/releases) bulabilirsin.
2. **İleri**’ye bas ve kurucunun bulduğu klasörü kontrol et. Oyun başka bir yerdeyse **Göz at** ile `LFS.exe` dosyasının bulunduğu klasörü seç.
3. **Kur**’a bas ve oyunu aç. LfsPad zaten kuruluysa **Güncelle**’ye bas. Tuş atamaların ve diğer ayarların korunur.

Kurucu, LFS’nin başlangıç betiğinde ayarlı olan InSim portunu kullanır. LfsPad’in kullandığı porta varsayılan olarak yalnızca bu bilgisayardan bağlanılabilir. Başka bir bilgisayardaki InSim aracını da kullanıyorsan [InSim ayarına](ARCHITECTURE.md#insim-bağlantısı) bak.

0.4.0 veya üzeri kuruluysa sonraki sürümleri oyun içinden kurabilirsin. Eski sürümden geçiyorsan GitHub’daki kurucuda **Güncelle**’yi seç.

İlk 0.2.0 paketini kurduysan yeni EXE’yi bir kez çalıştırıp **Güncelle**’ye bas. Bu işlem LfsPad’i ayrı bir dosyaya taşır, böylece RFS kendi yükleyicisini güncelleyebilir. Kaldırmak istediğinde aynı EXE’yi aç ve **LfsPad’i kaldır**’a bas. ZIP paketini tercih edersen [elle kurulum adımlarını](ARCHITECTURE.md#kurulum-betikleri) izleyebilirsin.

## Hangi kontrolcülerle çalışıyor?

Mod **Windows için Live for Speed 0.8C38, 0.8C39 ve 0.8C40’ın 32 bit sürümlerine** göre hazırlandı.

| Kontrolcü | Bağlantı |
|---|---|
| Xbox ve Windows’un XInput olarak tanıdığı diğer kollar | Logitech F710 kullanıyorsan arkadaki anahtarı **X** konumuna al. |
| SDL’nin tanıdığı diğer gamepad’ler | USB veya Bluetooth desteği modele bağlı. Titreşim için Windows sürücüsünün motorları desteklemesi gerekiyor. |
| DualShock 4, DualSense ve DualSense Edge | USB veya Bluetooth ile bağla. Titreşim için USB kullan. Titreşim desteği sürücüye de bağlı. |
| Sixaxis ve DualShock 3 | Windows’un kolu okuyabilmesi için uyumlu bir sürücü gerekiyor. |
| PS1 ve PS2 kolları | Tuşları ve analogları Windows’a tanıtan uyumlu bir USB adaptörü gerekiyor. |

F710’u oyunda denedik. PlayStation tuşlarını ve tetiklerini sanal cihazlarla kontrol ettik. Gerçek PlayStation kollarıyla USB ve Bluetooth denemeleri henüz yapılmadı. [Test notları](VALIDATION.md)

## Dil seçimi

Kurucunun sağ üstünden **Türkçe** veya **English** seç. Oyunda iki tetiği birlikte tut, **GENEL → Dil** seçeneğini sağ/sol ile değiştir, **LB/RB** ile **Kaydet** düğmesine geç ve A ile kaydet (B ile vazgeç). Ekran klavyesi de seçtiğin dile geçer.

## Menüde ilk tur

**D-pad** veya **sol analog** ile dolaş. Xbox’ta **A** ile seç, **B** ile geri dön. PlayStation’da aynı işi **Çarpı** ve **Daire** yapar. Bir düğmeye ulaşmak zorsa **R3**’e basıp sağ analogu fare gibi kullan. Yazı yazarken **Y** (PlayStation’da **Üçgen**) ekran klavyesini açar.

**Back**’i basılı tutunca bulunduğun menünün kısayollarını görürsün. Örneğin ana menüde **Back + aşağı** ile **Seçenekler**’e geç. Back’i bırakıp **A**’ya bas. Kısayolları değiştirmek, titreşimi ayarlamak veya bağlı kollar arasından seçim yapmak için menüde iki tetiği birlikte kısa süre basılı tut (**LT + RT** veya **L2 + R2**). [Tuşlar ve kısayollar](KONTROLLER.md)

Menü ipuçları ekranın sol ve sağ alt köşelerinde görünür. **LT + RT** ile LfsPad ayarlarını açıp **Kontrolcü simgeleri** satırından bunları kapatabilir veya yeniden açabilirsin. Değişikliği **Kaydet** ile onayla. LFS’de **Seçenekler → Kontroller** altında bir sürüş işlevinin tuş kutusunu açıp D-pad yönüne basarak atama yapabilirsin.

## Ayarlar, RFS ve güncellemeler

LFS’nin **Seçenekler** listesinden **LfsPad** sayfasını seç. **LT + RT** kısayolu da aynı sayfayı açar. Solda **GENEL**, **SÜRÜŞ** ve **KISAYOLLAR VE SÜRÜM** ayarlarını (kaydırıcılar dahil) doğrudan görürsün; **LB/RB** ile sağdaki **AYARLAR** işlem sütununa (**Tuş atamaları**, **Menü kısayolları**, **Kontrolcümü test et**, **Kaydet / Vazgeç**) geçebilirsin. RFS yüklüyse LFS menüsünde **LB + RB**’ye birlikte basarak RFS imlecini aç. Sağ analogla ilerle, **A** ile tıkla veya sürükle, D-pad ile kaydır ve **B** ile gezinmeye dön.

LfsPad açılışta GitHub’daki yeni sürümleri ve ön sürümleri denetler. Bildirimde **Tamam**’ı seçersen paketi indirip doğrular, LFS’yi kapatır ve kurulumdan sonra yeniden açar. Bildirim yarış dışında gösterilir. Sağ sütundaki **Güncelleme denetle** düğmesiyle veya **Sürüm** satırıyla istediğin zaman kontrol edebilirsin. Açılıştaki denetimi **Açılışta güncelleme** satırından kapatabilirsin.

## Gazı ve freni ayrı kullanmak

**Seçenekler → Kontroller** ekranında gaz ve fren eksenlerini **ayrı** seç. Ardından **Eksenler / FF** sayfasında **Gaz** için **Kaydırıcı 0** (sağ tetik), **Fren** için **Kaydırıcı 1** (sol tetik) seç. İkisinin yönünü de **düz** yap. Tetikleri birlikte sıktığında iki gösterge de hareket etmeli. Kaydırıcıları göremiyorsan oyunun listelediği gaz ve fren eksenlerini kullan.

## Kaynaktan derleme

Windows’ta CMake ve Ninja kuruluysa proje klasöründe PowerShell’i açıp şu komutları çalıştır. Kurulum EXE’sini `artifacts` klasöründe bulabilirsin.

```powershell
./tools/build.ps1
./tools/build-setup.ps1
```

[Modun çalışma şekli](ARCHITECTURE.md) · [Test notları](VALIDATION.md)

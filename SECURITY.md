# Security Policy · Güvenlik Politikası

[Ana Sayfa (TR)](README.md) · [Home (EN)](README.en.md)

---

## Türkçe

### Tasarım ve Güvenlik Yaklaşımı
- **Yerel InSim bağlantısı:** LfsPad varsayılan olarak InSim TCP/UDP dinleyicisini yalnızca `127.0.0.1` arayüzüne bağlar. Harici InSim araçları gerekmedikçe `AllowRemoteInSim` ayarı kapalı (`0`) kalır.
- **Doğrulanmış güncellemeler:** Oyun içi güncelleyici yalnızca izin verilen GitHub HTTPS alan adlarıyla (`api.github.com`, `github.com`, `release-assets.githubusercontent.com`, `objects.githubusercontent.com`) iletişim kurar, paket boyutunu sınırlar ve indirilen arşivi kurulumdan önce **SHA-256** özetiyle doğrular.
- **Gizlilik:** Tuş vuruşları, parolalar ve metin alanı içerikleri günlüğe (`LfsPad.log`) yazılmaz veya dışarı aktarılmaz.
- **Yedek bütünlüğü:** Kurulum ve kaldırma betikleri mevcut `LFS.exe`, DLL ve RFS dosyalarının SHA-256 özetlerini doğrular; sembolik bağlantıları (reparse point) reddeder.

### Güvenlik Açığı Bildirimi
Bir güvenlik açığı tespit edersen, herkese açık bir Issue açmak yerine lütfen GitHub üzerinde **Private Vulnerability Reporting** (özel güvenlik bildirimi) üzerinden veya depo sahibiyle iletişime geçerek ayrıntıları paylaş.

---

## English

### Security Design
- **Local-only InSim binding:** By default, LfsPad binds InSim listeners strictly to `127.0.0.1` unless `AllowRemoteInSim=1` is explicitly enabled in `LfsPad.ini`.
- **SHA-256 verified updates:** The in-game updater restricts HTTPS connections and redirects to allowlisted GitHub domains, enforces size limits, and verifies archive **SHA-256** digests before installing.
- **Privacy:** Passwords and typed text-field contents are never logged or transmitted.
- **Safe installer backups:** Setup/install scripts verify SHA-256 checksums and reject directory junctions / reparse points.

### Reporting a Vulnerability
If you discover a security issue, please report it responsibly via GitHub's security advisory / contact channel before public disclosure.

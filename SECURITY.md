# Security Policy / Güvenlik Politikası

[Ana Sayfa (TR)](README.md) | [Home (EN)](README.en.md)

---

## Türkçe

LfsPad varsayılan olarak InSim TCP/UDP bağlantısını yalnızca `127.0.0.1` üzerinde açar. Ağdaki başka bir InSim aracının bağlanmasını istemedikçe `AllowRemoteInSim` ayarını `0` olarak bırakın.

Oyun içi güncelleyici yalnızca `api.github.com`, `github.com`, `release-assets.githubusercontent.com` ve `objects.githubusercontent.com` adreslerine HTTPS ile bağlanır, indirme boyutunu sınırlar ve paketi kurmadan önce SHA-256 özetini kontrol eder.

Tuş vuruşları, parolalar ve yazı alanlarına girilen metinler `LfsPad.log` dosyasına yazılmaz veya dışarı gönderilmez. Kurulum ve kaldırma araçları `LFS.exe` ile DLL dosyalarının SHA-256 özetlerini doğrular ve sembolik bağlantıları (reparse point) kabul etmez.

### Güvenlik açığı bildirimi

Bir açık bulursanız herkese açık Issue açmak yerine GitHub üzerindeki Private Vulnerability Reporting kanalından veya doğrudan depo sahibiyle iletişime geçerek bildirin.

---

## English

By default, LfsPad binds its InSim TCP/UDP listener to `127.0.0.1`. Leave `AllowRemoteInSim` set to `0` unless you need an InSim client on another machine to connect.

The in-game updater only talks to `api.github.com`, `github.com`, `release-assets.githubusercontent.com`, and `objects.githubusercontent.com` over HTTPS, caps download size, and checks the SHA-256 digest before installing.

Keystrokes, passwords, and text-field contents are not logged to `LfsPad.log` or sent anywhere. The installer and scripts check SHA-256 digests for `LFS.exe` and the DLLs, and they reject directory junctions and reparse points.

### Reporting a vulnerability

If you find a security issue, please use GitHub's Private Vulnerability Reporting or contact the maintainer privately before posting it publicly.

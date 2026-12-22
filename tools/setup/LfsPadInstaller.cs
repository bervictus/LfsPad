using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace LfsPadSetup
{
    public static class SetupLocale
    {
        public static readonly string[] SupportedCodes = new[] { "en", "tr", "de", "fr", "es", "pt-BR", "pl", "ru" };
        public static readonly string[] ComboLabels = new[] { "EN", "TR", "DE", "FR", "ES", "PT", "PL", "RU" };

        private static readonly Dictionary<string, string[]> Table = new Dictionary<string, string[]>(StringComparer.Ordinal)
        {
            // Order: EN, TR, DE, FR, ES, PT-BR, PL, RU
            { "already_open", new[] {
                "LfsPad Setup is already open.",
                "Bir LfsPad kurulum penceresi zaten açık.",
                "LfsPad-Setup ist bereits geöffnet.",
                "L'installation de LfsPad est déjà ouverte.",
                "El instalador de LfsPad ya está abierto.",
                "O instalador do LfsPad já está aberto.",
                "Instalator LfsPad jest już otwarty.",
                "Установщик LfsPad уже открыт." } },
            { "window_title", new[] {
                "LfsPad Setup", "LfsPad Kurulumu", "LfsPad-Setup", "Installation LfsPad",
                "Instalación de LfsPad", "Instalação do LfsPad", "Instalator LfsPad", "Установка LfsPad" } },
            { "header_sub", new[] {
                "Gamepad support for Live for Speed ({0})",
                "Live for Speed gamepad desteği ({0})",
                "Gamepad-Support für Live for Speed ({0})",
                "Support manette pour Live for Speed ({0})",
                "Soporte de mando para Live for Speed ({0})",
                "Suporte a controle para Live for Speed ({0})",
                "Obsługa pada dla Live for Speed ({0})",
                "Поддержка геймпадов для Live for Speed ({0})" } },
            { "pick_folder", new[] {
                "Choose the folder containing LFS.exe",
                "LFS.exe dosyasının bulunduğu klasörü seçin",
                "Ordner mit LFS.exe auswählen",
                "Choisissez le dossier contenant LFS.exe",
                "Elige la carpeta que contiene LFS.exe",
                "Escolha a pasta que contém LFS.exe",
                "Wybierz folder zawierający LFS.exe",
                "Выберите папку с LFS.exe" } },
            { "folder_label", new[] {
                "Game folder (LFS.exe):", "Oyun klasörü (LFS.exe):", "Spielordner (LFS.exe):",
                "Dossier du jeu (LFS.exe) :", "Carpeta del juego (LFS.exe):", "Pasta do jogo (LFS.exe):",
                "Folder gry (LFS.exe):", "Папка игры (LFS.exe):" } },
            { "browse", new[] {
                "Browse…", "Göz at…", "Durchsuchen…", "Parcourir…",
                "Examinar…", "Procurar…", "Przeglądaj…", "Обзор…" } },
            { "running_banner", new[] {
                "Live for Speed is running. Close it before continuing.",
                "Live for Speed açık. Devam etmeden önce kapatın.",
                "Live for Speed läuft. Vor dem Fortfahren schließen.",
                "Live for Speed est lancé. Fermez-le avant de continuer.",
                "Live for Speed está abierto. Ciérralo antes de continuar.",
                "Live for Speed está aberto. Feche antes de continuar.",
                "Live for Speed jest uruchomiony. Zamknij grę.",
                "Live for Speed запущена. Закройте игру." } },
            { "checking_build", new[] {
                "Checking LFS.exe build…", "LFS.exe sürümü kontrol ediliyor…",
                "LFS.exe-Version wird geprüft…", "Vérification de LFS.exe…",
                "Comprobando versión de LFS.exe…", "Verificando versão do LFS.exe…",
                "Sprawdzanie wersji LFS.exe…", "Проверка версии LFS.exe…" } },
            { "status_update", new[] {
                "Found LFS {0}. Existing installation can be updated.",
                "LFS {0} bulundu. Mevcut kurulum güncellenebilir.",
                "LFS {0} gefunden. Installation kann aktualisiert werden.",
                "LFS {0} trouvé. L'installation peut être mise à jour.",
                "LFS {0} encontrado. La instalación puede actualizarse.",
                "LFS {0} encontrado. A instalação pode ser atualizada.",
                "Znaleziono LFS {0}. Można zaktualizować.",
                "Найдена LFS {0}. Можно обновить." } },
            { "status_auto", new[] {
                "Found LFS {0} automatically. Ready to install.",
                "LFS {0} otomatik bulundu. Kuruluma hazır.",
                "LFS {0} automatisch gefunden. Bereit zur Installation.",
                "LFS {0} détecté automatiquement. Prêt à installer.",
                "LFS {0} detectado automáticamente. Listo para instalar.",
                "LFS {0} detectado automaticamente. Pronto para instalar.",
                "Automatycznie znaleziono LFS {0}. Gotowe do instalacji.",
                "LFS {0} найдена автоматически. Готово к установке." } },
            { "status_ready", new[] {
                "Found LFS {0}. Ready to install.",
                "LFS {0} bulundu. Kuruluma hazır.",
                "LFS {0} gefunden. Bereit zur Installation.",
                "LFS {0} trouvé. Prêt à installer.",
                "LFS {0} encontrado. Listo para instalar.",
                "LFS {0} encontrado. Pronto para instalar.",
                "Znaleziono LFS {0}. Gotowe do instalacji.",
                "Найдена LFS {0}. Готово к установке." } },
            { "status_unsupported", new[] {
                "Unsupported LFS.exe build. Supported: {0}.",
                "Desteklenmeyen LFS.exe sürümü. Desteklenenler: {0}.",
                "Nicht unterstützte LFS.exe. Unterstützt: {0}.",
                "Version LFS.exe non supportée. Supportées : {0}.",
                "Versión LFS.exe no soportada. Soportadas: {0}.",
                "Versão LFS.exe não suportada. Suportadas: {0}.",
                "Nieobsługiwana wersja LFS.exe. Obsługiwane: {0}.",
                "Неподдерживаемая версия LFS.exe. Поддержка: {0}." } },
            { "searching", new[] {
                "Searching for Live for Speed…", "Live for Speed klasörü aranıyor…",
                "Live for Speed wird gesucht…", "Recherche de Live for Speed…",
                "Buscando Live for Speed…", "Procurando Live for Speed…",
                "Szukanie Live for Speed…", "Поиск Live for Speed…" } },
            { "select_hint", new[] {
                "Select the folder containing LFS.exe (e.g. C:\\LFS).",
                "LFS.exe dosyasının bulunduğu klasörü seçin (ör. C:\\LFS).",
                "Ordner mit LFS.exe wählen (z. B. C:\\LFS).",
                "Sélectionnez le dossier de LFS.exe (ex. C:\\LFS).",
                "Elige la carpeta de LFS.exe (ej. C:\\LFS).",
                "Selecione a pasta do LFS.exe (ex.: C:\\LFS).",
                "Wybierz folder z LFS.exe (np. C:\\LFS).",
                "Выберите папку с LFS.exe (напр. C:\\LFS)." } },
            { "summary_update_title", new[] {
                "What will be updated:", "Güncellemede yapılacaklar:",
                "Was aktualisiert wird:", "Ce qui sera mis à jour :",
                "Qué se actualizará:", "O que será atualizado:",
                "Co zostanie zaktualizowane:", "Что будет обновлено:" } },
            { "summary_install_title", new[] {
                "What will be installed:", "Kurulumda yapılacaklar:",
                "Was installiert wird:", "Ce qui sera installé :",
                "Qué se instalará:", "O que será instalado:",
                "Co zostanie zainstalowane:", "Что будет установлено:" } },
            { "summary_update_body", new[] {
                "• Updates dxgi.dll (keeps your existing settings)\r\n• Sets up autoexec.lfs (/insim) and cfg.txt (OutSim) if needed\r\n• Backs up previous files under addons\\LfsPad\\backups",
                "• dxgi.dll güncellenir (mevcut ayarlarınız korunur)\r\n• Gerekirse autoexec.lfs (/insim) ve cfg.txt (OutSim) düzenlenir\r\n• Önceki dosyalar addons\\LfsPad\\backups içine yedeklenir",
                "• Aktualisiert dxgi.dll (Einstellungen bleiben erhalten)\r\n• Richtet autoexec.lfs (/insim) und cfg.txt (OutSim) ein\r\n• Sichert alte Dateien unter addons\\LfsPad\\backups",
                "• Met à jour dxgi.dll (paramètres conservés)\r\n• Configure autoexec.lfs (/insim) et cfg.txt (OutSim)\r\n• Sauvegarde dans addons\\LfsPad\\backups",
                "• Actualiza dxgi.dll (mantiene tus ajustes)\r\n• Configura autoexec.lfs (/insim) y cfg.txt (OutSim)\r\n• Crea copia en addons\\LfsPad\\backups",
                "• Atualiza dxgi.dll (mantém suas configurações)\r\n• Configura autoexec.lfs (/insim) e cfg.txt (OutSim)\r\n• Faz backup em addons\\LfsPad\\backups",
                "• Aktualizuje dxgi.dll (ustawienia zostają)\r\n• Konfiguruje autoexec.lfs (/insim) i cfg.txt (OutSim)\r\n• Tworzy kopię w addons\\LfsPad\\backups",
                "• Обновляет dxgi.dll (настройки сохраняются)\r\n• Настраивает autoexec.lfs (/insim) и cfg.txt (OutSim)\r\n• Резервная копия в addons\\LfsPad\\backups" } },
            { "summary_install_body", new[] {
                "• Copies dxgi.dll and default LfsPad.ini to the game folder\r\n• Sets up data\\script\\autoexec.lfs (/insim) and cfg.txt (OutSim Mode 2)\r\n• Backs up changed files so you can uninstall later",
                "• dxgi.dll ve varsayılan LfsPad.ini oyun klasörüne kopyalanır\r\n• data\\script\\autoexec.lfs (/insim) ve cfg.txt (OutSim Mode 2) ayarlanır\r\n• Değişen dosyalar yedeklenir; istediğiniz zaman kaldırabilirsiniz",
                "• Kopiert dxgi.dll und LfsPad.ini in den Spielordner\r\n• Richtet autoexec.lfs (/insim) und cfg.txt (OutSim Mode 2) ein\r\n• Sichert geänderte Dateien zur späteren Deinstallation",
                "• Copie dxgi.dll et LfsPad.ini dans le jeu\r\n• Configure autoexec.lfs (/insim) et cfg.txt (OutSim Mode 2)\r\n• Sauvegarde les fichiers modifiés",
                "• Copia dxgi.dll y LfsPad.ini en el juego\r\n• Configura autoexec.lfs (/insim) y cfg.txt (OutSim Mode 2)\r\n• Guarda copia de los archivos modificados",
                "• Copia dxgi.dll e LfsPad.ini para o jogo\r\n• Configura autoexec.lfs (/insim) e cfg.txt (OutSim Mode 2)\r\n• Faz backup dos arquivos alterados",
                "• Kopiuje dxgi.dll i LfsPad.ini do folderu gry\r\n• Konfiguruje autoexec.lfs (/insim) i cfg.txt (OutSim Mode 2)\r\n• Zapisuje kopię zmienionych plików",
                "• Копирует dxgi.dll и LfsPad.ini в папку игры\r\n• Настраивает autoexec.lfs (/insim) и cfg.txt (OutSim Mode 2)\r\n• Сохраняет копии изменённых файлов" } },
            { "folder_prefix", new[] {
                "Folder: ", "Klasör: ", "Ordner: ", "Dossier : ",
                "Carpeta: ", "Pasta: ", "Folder: ", "Папка: " } },
            { "done_uninstalled", new[] {
                "LfsPad uninstalled", "LfsPad kaldırıldı", "LfsPad deinstalliert", "LfsPad désinstallé",
                "LfsPad desinstalado", "LfsPad desinstalado", "LfsPad odinstalowany", "LfsPad удалён" } },
            { "done_current", new[] {
                "LfsPad is already up to date", "LfsPad zaten güncel", "LfsPad ist aktuell", "LfsPad est déjà à jour",
                "LfsPad ya está al día", "LfsPad já está atualizado", "LfsPad jest już aktualny", "LfsPad уже обновлён" } },
            { "done_updated", new[] {
                "LfsPad updated", "LfsPad güncellendi", "LfsPad aktualisiert", "LfsPad mis à jour",
                "LfsPad actualizado", "LfsPad atualizado", "LfsPad zaktualizowany", "LfsPad обновлён" } },
            { "done_installed", new[] {
                "LfsPad installed", "LfsPad kuruldu", "LfsPad installiert", "LfsPad installé",
                "LfsPad instalado", "LfsPad instalado", "LfsPad zainstalowany", "LfsPad установлен" } },
            { "done_hint_uninstall", new[] {
                "Backed-up files were restored. You can reinstall anytime with this setup.",
                "Yedeklenen dosyalar geri yüklendi. İsterseniz bu araçla yeniden kurabilirsiniz.",
                "Gesicherte Dateien wurden wiederhergestellt.",
                "Les fichiers sauvegardés ont été restaurés.",
                "Se restauraron los archivos de copia de seguridad.",
                "Os arquivos de backup foram restaurados.",
                "Przywrócono pliki z kopii zapasowej.",
                "Резервные копии файлов восстановлены." } },
            { "done_hint_install", new[] {
                "Open Options -> Controls -> Gamepad in Live for Speed. Display and language options are under Display and Misc.",
                "LFS açıldığında Seçenekler -> Kontroller -> Gamepad sekmesinden ayarları yapabilirsiniz. Ek ayarlar Görünüm ve Diğer sekmelerindedir.",
                "Öffnen Sie Optionen -> Steuerung -> Gamepad in LFS. Anzeige und Sprache unter Anzeige/Sonstige.",
                "Ouvrez Options -> Contrôles -> Gamepad dans LFS. Affichage et langue dans Affichage/Divers.",
                "Abre Opciones -> Controles -> Gamepad en LFS. Pantalla e idioma en Pantalla y Otros.",
                "Abra Opções -> Controles -> Gamepad no LFS. Tela e idioma em Tela e Diversos.",
                "Otwórz Opcje -> Sterowanie -> Gamepad w LFS. Język i HUD są w Ekran i Różne.",
                "Откройте Настройки -> Управление -> Gamepad в LFS. Язык и HUD в Экран и Прочее." } },
            { "launch_check", new[] {
                "Launch Live for Speed on exit", "Kapatırken Live for Speed'i başlat",
                "Live for Speed beim Beenden starten", "Lancer Live for Speed à la fermeture",
                "Abrir Live for Speed al salir", "Abrir Live for Speed ao sair",
                "Uruchom Live for Speed po zamknięciu", "Запустить Live for Speed после закрытия" } },
            { "link_diag", new[] {
                "Diagnose / Repair", "Tanılama / Onar", "Diagnose / Reparieren", "Diagnostic / Réparer",
                "Diagnóstico / Reparar", "Diagnóstico / Reparar", "Diagnostyka / Napraw", "Диагностика / Ремонт" } },
            { "link_uninstall", new[] {
                "Uninstall", "Kaldır", "Deinstallieren", "Désinstaller",
                "Desinstalar", "Desinstalar", "Odinstaluj", "Удалить" } },
            { "link_licenses", new[] {
                "Licenses", "Lisanslar", "Lizenzen", "Licences",
                "Licencias", "Licenças", "Licencje", "Лицензии" } },
            { "btn_close", new[] {
                "Close", "Kapat", "Schließen", "Fermer", "Cerrar", "Fechar", "Zamknij", "Закрыть" } },
            { "btn_finish", new[] {
                "Finish", "Bitir", "Fertig", "Terminer", "Finalizar", "Concluir", "Zakończ", "Готово" } },
            { "btn_update", new[] {
                "Update", "Güncelle", "Aktualisieren", "Mettre à jour",
                "Actualizar", "Atualizar", "Aktualizuj", "Обновить" } },
            { "btn_install", new[] {
                "Install", "Kur", "Installieren", "Installer", "Instalar", "Instalar", "Zainstaluj", "Установить" } },
            { "err_no_lfs", new[] {
                "LFS.exe was not found in the selected folder.",
                "Seçilen klasörde LFS.exe bulunamadı.",
                "LFS.exe wurde im gewählten Ordner nicht gefunden.",
                "LFS.exe introuvable dans ce dossier.",
                "No se encontró LFS.exe en esta carpeta.",
                "LFS.exe não encontrado nesta pasta.",
                "Nie znaleziono LFS.exe w tym folderze.",
                "LFS.exe не найден в выбранной папке." } },
            { "err_unsupported_build", new[] {
                "Unsupported LFS build. Supported builds: {0}.",
                "Bu klasörde desteklenmeyen bir LFS sürümü var. Desteklenen sürümler: {0}.",
                "Nicht unterstützte LFS-Version. Unterstützt: {0}.",
                "Version LFS non supportée. Supportées : {0}.",
                "Versión de LFS no soportada. Soportadas: {0}.",
                "Versão do LFS não suportada. Suportadas: {0}.",
                "Nieobsługiwana wersja LFS. Obsługiwane: {0}.",
                "Неподдерживаемая версия LFS. Поддержка: {0}." } },
            { "err_running", new[] {
                "Close Live for Speed before continuing.",
                "Live for Speed açık. Oyunu kapatıp tekrar deneyin.",
                "Schließen Sie Live for Speed zuerst.",
                "Fermez Live for Speed avant de continuer.",
                "Cierra Live for Speed antes de continuar.",
                "Feche o Live for Speed antes de continuar.",
                "Zamknij Live for Speed przed kontynuowaniem.",
                "Закройте Live for Speed перед продолжением." } },
            { "confirm_uninstall", new[] {
                "Uninstall LfsPad from this folder?",
                "Bu klasördeki LfsPad kaldırılsın mı?",
                "LfsPad aus diesem Ordner entfernen?",
                "Désinstaller LfsPad de ce dossier ?",
                "¿Desinstalar LfsPad de esta carpeta?",
                "Desinstalar o LfsPad desta pasta?",
                "Odinstalować LfsPad z tego folderu?",
                "Удалить LfsPad из этой папки?" } },
            { "work_uninstall", new[] {
                "Uninstalling LfsPad…", "LfsPad kaldırılıyor…", "LfsPad wird entfernt…", "Désinstallation de LfsPad…",
                "Desinstalando LfsPad…", "Desinstalando LfsPad…", "Odinstalowywanie LfsPad…", "Удаление LfsPad…" } },
            { "work_update", new[] {
                "Updating LfsPad…", "LfsPad güncelleniyor…", "LfsPad wird aktualisiert…", "Mise à jour de LfsPad…",
                "Actualizando LfsPad…", "Atualizando LfsPad…", "Aktualizacja LfsPad…", "Обновление LfsPad…" } },
            { "work_install", new[] {
                "Installing LfsPad…", "LfsPad kuruluyor…", "LfsPad wird installiert…", "Installation de LfsPad…",
                "Instalando LfsPad…", "Instalando LfsPad…", "Instalacja LfsPad…", "Установка LfsPad…" } },
            { "err_incomplete", new[] {
                "The setup file is incomplete. Download it again.",
                "Kurulum dosyası eksik. EXE dosyasını yeniden indirin.",
                "Die Setup-Datei ist unvollständig. Bitte erneut laden.",
                "Fichier d'installation incomplet. Téléchargez-le à nouveau.",
                "El instalador está incompleto. Descárgalo de nuevo.",
                "O instalador está incompleto. Baixe novamente.",
                "Plik instalatora jest niekompletny. Pobierz ponownie.",
                "Файл установщика повреждён. Скачайте его снова." } },
            { "licenses_title", new[] {
                "Third-party licenses", "Üçüncü taraf lisansları", "Drittanbieter-Lizenzen", "Licences tierces",
                "Licencias de terceros", "Licenças de terceiros", "Licencje zewnętrzne", "Сторонние лицензии" } },
            { "diag_title", new[] {
                "LfsPad Diagnostics & Repair", "LfsPad Tanılama ve Onarım",
                "LfsPad Diagnose & Reparatur", "Diagnostic & réparation LfsPad",
                "Diagnóstico y reparación LfsPad", "Diagnóstico e reparo LfsPad",
                "Diagnostyka i naprawa LfsPad", "Диагностика и ремонт LfsPad" } },
            { "diag_running", new[] {
                "Live for Speed is running. Close it to repair.",
                "Live for Speed açık. Onarım için oyunu kapatın.",
                "Live for Speed läuft. Zum Reparieren schließen.",
                "Live for Speed est lancé. Fermez-le pour réparer.",
                "Live for Speed está abierto. Ciérralo para reparar.",
                "Live for Speed está aberto. Feche para reparar.",
                "Live for Speed jest uruchomiony. Zamknij, aby naprawić.",
                "Live for Speed запущена. Закройте для ремонта." } },
            { "diag_repair_btn", new[] {
                "Repair Installation", "Kurulumu Onar", "Installation reparieren", "Réparer l'installation",
                "Reparar instalación", "Reparar instalação", "Napraw instalację", "Починить установку" } },
            { "diag_open_log", new[] {
                "Open Log", "Günlüğü Aç", "Log öffnen", "Ouvrir le journal",
                "Abrir registro", "Abrir log", "Otwórz log", "Открыть лог" } },
            { "diag_open_folder", new[] {
                "Open Folder", "Klasörü Aç", "Ordner öffnen", "Ouvrir le dossier",
                "Abrir carpeta", "Abrir pasta", "Otwórz folder", "Открыть папку" } },
            { "err_invalid_path", new[] {
                "The game folder path is invalid.", "Oyun klasörünün yolu geçersiz.",
                "Der Spielpfad ist ungültig.", "Chemin du jeu invalide.",
                "La ruta del juego no es válida.", "O caminho da pasta é inválido.",
                "Ścieżka folderu gry jest nieprawidłowa.", "Неверный путь к папке игры." } },
            { "err_no_dir", new[] {
                "LFS directory not found.", "LFS klasörü bulunamadı.",
                "LFS-Ordner nicht gefunden.", "Dossier LFS introuvable.",
                "Carpeta de LFS no encontrada.", "Pasta do LFS não encontrada.",
                "Nie znaleziono folderu LFS.", "Папка LFS не найдена." } },
            { "err_bad_insim", new[] {
                "The InSim port in autoexec.lfs is invalid. Use a port from 1 to 65535 after /insim.",
                "autoexec.lfs dosyasındaki InSim portu geçersiz. /insim komutunda 1 ile 65535 arasında bir port kullanın.",
                "Ungültiger InSim-Port in autoexec.lfs (1-65535).",
                "Port InSim invalide dans autoexec.lfs (1-65535).",
                "Puerto InSim inválido en autoexec.lfs (1-65535).",
                "Porta InSim inválida em autoexec.lfs (1-65535).",
                "Nieprawidłowy port InSim w autoexec.lfs (1-65535).",
                "Неверный порт InSim в autoexec.lfs (1-65535)." } },
            { "err_other_dxgi", new[] {
                "Another dxgi.dll is already installed in the game folder.",
                "Oyun klasöründe başka bir moda ait dxgi.dll var. Kurulum bu dosyayı değiştirmedi.",
                "Eine andere dxgi.dll ist bereits vorhanden.",
                "Une autre dxgi.dll existe déjà dans le dossier.",
                "Ya existe otra dxgi.dll en la carpeta.",
                "Já existe outra dxgi.dll na pasta.",
                "W folderze jest już inny plik dxgi.dll.",
                "В папке уже есть другой файл dxgi.dll." } },
            { "res_already", new[] {
                "This version is already installed.", "Bu LfsPad sürümü zaten kurulu.",
                "Diese Version ist bereits installiert.", "Cette version est déjà installée.",
                "Esta versión ya está instalada.", "Esta versão já está instalada.",
                "Ta wersja jest już zainstalowana.", "Эта версия уже установлена." } },
            { "res_repaired", new[] {
                "LfsPad installation repaired. You can start LFS.",
                "LfsPad kurulumu onarıldı. LFS'yi açabilirsiniz.",
                "LfsPad repariert. Sie können LFS starten.",
                "LfsPad réparé. Vous pouvez lancer LFS.",
                "LfsPad reparado. Ya puedes abrir LFS.",
                "LfsPad reparado. Você pode abrir o LFS.",
                "Naprawiono LfsPad. Możesz uruchomić LFS.",
                "LfsPad восстановлен. Можно запускать LFS." } },
            { "res_updated", new[] {
                "LfsPad has been updated. You can start LFS.",
                "LfsPad güncellendi. LFS'yi açabilirsiniz.",
                "LfsPad aktualisiert. Sie können LFS starten.",
                "LfsPad mis à jour. Vous pouvez lancer LFS.",
                "LfsPad actualizado. Ya puedes abrir LFS.",
                "LfsPad atualizado. Você pode abrir o LFS.",
                "Zaktualizowano LfsPad. Możesz uruchomić LFS.",
                "LfsPad обновлён. Можно запускать LFS." } },
            { "res_installed", new[] {
                "LfsPad is installed. You can start LFS.",
                "LfsPad kuruldu. LFS'yi açabilirsiniz.",
                "LfsPad installiert. Sie können LFS starten.",
                "LfsPad installé. Vous pouvez lancer LFS.",
                "LfsPad instalado. Ya puedes abrir LFS.",
                "LfsPad instalado. Você pode abrir o LFS.",
                "Zainstalowano LfsPad. Możesz uruchomić LFS.",
                "LfsPad установлен. Можно запускать LFS." } },
            { "err_not_installed", new[] {
                "No active LfsPad installation was found.",
                "Aktif LfsPad kurulumu bulunamadı.",
                "Keine aktive LfsPad-Installation gefunden.",
                "Aucune installation LfsPad active trouvée.",
                "No se encontró instalación activa de LfsPad.",
                "Nenhuma instalação ativa do LfsPad encontrada.",
                "Nie znaleziono aktywnej instalacji LfsPad.",
                "Активная установка LfsPad не найдена." } },
            { "res_uninstalled", new[] {
                "LfsPad has been uninstalled.",
                "LfsPad oyun klasöründen kaldırıldı.",
                "LfsPad wurde entfernt.",
                "LfsPad a été désinstallé.",
                "LfsPad se ha desinstalado.",
                "LfsPad foi desinstalado.",
                "LfsPad został odinstalowany.",
                "LfsPad удалён." } },
            { "diag_warn_tag", new[] { "[WARN] ", "[UYARI] ", "[WARN] ", "[AVERT] ", "[AVISO] ", "[AVISO] ", "[OSTRZ] ", "[ВНИМ] " } },
            { "diag_err_tag", new[] { "[ERR] ", "[HATA] ", "[FEHLER] ", "[ERR] ", "[ERR] ", "[ERRO] ", "[BŁĄD] ", "[ОШИБ] " } },
            { "diag_log_hdr", new[] {
                "--- Recent LfsPad.log lines ---", "--- Son LfsPad.log satırları ---",
                "--- Letzte LfsPad.log-Zeilen ---", "--- Dernières lignes LfsPad.log ---",
                "--- Últimas líneas de LfsPad.log ---", "--- Últimas linhas do LfsPad.log ---",
                "--- Ostatnie linie LfsPad.log ---", "--- Последние строки LfsPad.log ---" } },
            { "diag_lbl_folder", new[] {
                "Game folder", "Oyun klasörü", "Spielordner", "Dossier du jeu",
                "Carpeta del juego", "Pasta do jogo", "Folder gry", "Папка игры" } },
            { "diag_folder_missing", new[] {
                "Folder not found.", "Klasör bulunamadı.", "Ordner nicht gefunden.", "Dossier introuvable.",
                "Carpeta no encontrada.", "Pasta não encontrada.", "Nie znaleziono folderu.", "Папка не найдена." } },
            { "diag_lfs_missing", new[] {
                "LFS.exe was not found.", "LFS.exe bulunamadı.", "LFS.exe nicht gefunden.", "LFS.exe introuvable.",
                "LFS.exe no encontrado.", "LFS.exe não encontrado.", "Nie znaleziono LFS.exe.", "LFS.exe не найден." } },
            { "diag_verified", new[] {
                "Verified: ", "Doğrulandı: ", "Geprüft: ", "Vérifié : ",
                "Verificado: ", "Verificado: ", "Zweryfikowano: ", "Проверено: " } },
            { "diag_aob", new[] {
                "Not in verified list (AoB mode required).",
                "Doğrulanmış listede yok (AoB modu kullanılacak).",
                "Nicht in der Liste (AoB-Modus nötig).",
                "Absent de la liste (mode AoB requis).",
                "No está en la lista (requiere modo AoB).",
                "Fora da lista (requer modo AoB).",
                "Brak na liście (wymaga trybu AoB).",
                "Нет в списке (нужен режим AoB)." } },
            { "diag_rec_missing", new[] {
                "Installation record missing.", "Kurulum kaydı yok.", "Installationsprotokoll fehlt.", "Journal d'installation absent.",
                "Falta el registro.", "Registro ausente.", "Brak zapisu instalacji.", "Нет записи об установке." } },
            { "diag_rec_ok", new[] {
                "Valid.", "Geçerli.", "Gültig.", "Valide.", "Válido.", "Válido.", "Poprawny.", "Корректна." } },
            { "diag_rec_bad", new[] {
                "Mismatch or corrupt record: ", "Uyumsuz/bozuk kayıt: ", "Abweichung/defekt: ", "Incohérence : ",
                "Registro inválido: ", "Registro inválido: ", "Błędny zapis: ", "Ошибка записи: " } },
            { "diag_dxgi_missing", new[] {
                "dxgi.dll is missing.", "dxgi.dll eksik.", "dxgi.dll fehlt.", "dxgi.dll manquant.",
                "Falta dxgi.dll.", "dxgi.dll ausente.", "Brak dxgi.dll.", "Отсутствует dxgi.dll." } },
            { "diag_dxgi_other", new[] {
                "A dxgi.dll from another mod was detected (will not overwrite).",
                "Başka bir moda ait dxgi.dll algılandı (üzerine yazılmayacak).",
                "Andere dxgi.dll erkannt (wird nicht überschrieben).",
                "Autre dxgi.dll détectée (non écrasée).",
                "Se detectó otra dxgi.dll (no se sobrescribirá).",
                "Outra dxgi.dll detectada (não será substituída).",
                "Wykryto inny dxgi.dll (nie zostanie nadpisany).",
                "Обнаружен чужой dxgi.dll (не перезаписывается)." } },
            { "diag_dxgi_match", new[] {
                "Matches the 32-bit DLL in this setup.",
                "Kurulumdaki 32-bit DLL ile eşleşiyor.",
                "Entspricht der 32-Bit-DLL in diesem Setup.",
                "Correspond à la DLL 32 bits du setup.",
                "Coincide con la DLL de 32 bits.",
                "Confere com a DLL de 32 bits.",
                "Zgodny z 32-bitowym DLL instalatora.",
                "Совпадает с 32-битной DLL установщика." } },
            { "diag_dxgi_old", new[] {
                "Different or older LfsPad DLL installed (can update or repair).",
                "Farklı veya eski bir LfsPad DLL sürümü kurulu (güncelleyebilir veya onarabilirsiniz).",
                "Andere/ältere LfsPad-DLL (Update/Reparatur möglich).",
                "DLL LfsPad différente/ancienne (réparation possible).",
                "DLL de LfsPad diferente o antigua (se puede reparar).",
                "DLL do LfsPad diferente ou antiga (pode reparar).",
                "Inna/starsza DLL LfsPad (można naprawić).",
                "Другая/старая DLL LfsPad (можно обновить)." } },
            { "diag_dxgi_valid", new[] {
                "Valid 32-bit Windows DLL.", "Geçerli 32-bit Windows DLL.",
                "Gültige 32-Bit-Windows-DLL.", "DLL Windows 32 bits valide.",
                "DLL de Windows 32 bits válida.", "DLL Windows 32 bits válida.",
                "Poprawna 32-bitowa biblioteka DLL.", "Корректная 32-битная DLL." } },
            { "diag_autoexec_missing", new[] {
                "data\\script\\autoexec.lfs missing (/insim not set).",
                "data\\script\\autoexec.lfs bulunamadı (/insim eksik).",
                "data\\script\\autoexec.lfs fehlt (/insim fehlt).",
                "data\\script\\autoexec.lfs absent (/insim manquant).",
                "Falta data\\script\\autoexec.lfs (/insim ausente).",
                "data\\script\\autoexec.lfs ausente (/insim faltando).",
                "Brak data\\script\\autoexec.lfs (brak /insim).",
                "Нет data\\script\\autoexec.lfs (нет /insim)." } },
            { "diag_insim_missing", new[] {
                "Missing /insim <port> command.", "/insim <port> komutu eksik.",
                "Befehl /insim <port> fehlt.", "Commande /insim <port> absente.",
                "Falta /insim <port>.", "Falta /insim <port>.",
                "Brak /insim <port>.", "Нет команды /insim <port>." } },
            { "diag_insim_mismatch", new[] {
                "/insim {0}, but LfsPad.ini InSimPort={1}.",
                "/insim {0}, fakat LfsPad.ini InSimPort={1}.",
                "/insim {0}, aber LfsPad.ini InSimPort={1}.",
                "/insim {0}, mais LfsPad.ini InSimPort={1}.",
                "/insim {0}, pero LfsPad.ini InSimPort={1}.",
                "/insim {0}, mas LfsPad.ini InSimPort={1}.",
                "/insim {0}, ale LfsPad.ini InSimPort={1}.",
                "/insim {0}, но в LfsPad.ini InSimPort={1}." } },
            { "diag_outsim_on", new[] {
                "Enabled (OutSim Mode {0}).", "Etkin (OutSim Mode {0}).",
                "Aktiv (OutSim Mode {0}).", "Actif (OutSim Mode {0}).",
                "Activado (OutSim Mode {0}).", "Ativado (OutSim Mode {0}).",
                "Włączony (OutSim Mode {0}).", "Включён (OutSim Mode {0})." } },
            { "diag_outsim_off", new[] {
                "Off (enable OutSim in cfg.txt for wheel slip and ABS rumble).",
                "Kapalı (tekerlek kayması ve ABS titreşimi için cfg.txt içinde OutSim açık olmalı).",
                "Aus (für Schlupf/ABS-Vibration OutSim in cfg.txt aktivieren).",
                "Désactivé (activez OutSim dans cfg.txt pour glisse/ABS).",
                "Apagado (activa OutSim en cfg.txt para derrape y ABS).",
                "Desligado (ative OutSim em cfg.txt para destracionamento/ABS).",
                "Wyłączony (włącz OutSim w cfg.txt dla uślizgu i ABS).",
                "Выключен (включите OutSim в cfg.txt для сноса и ABS)." } },
            { "diag_log_ok", new[] {
                "Present ({0} bytes).", "Mevcut ({0} bayt).",
                "Vorhanden ({0} Bytes).", "Présent ({0} octets).",
                "Presente ({0} bytes).", "Presente ({0} bytes).",
                "Istnieje ({0} bajtów).", "Есть ({0} байт)." } },
            { "diag_log_err", new[] {
                "Could not be read.", "Okunamadı.", "Nicht lesbar.", "Illisible.",
                "No se pudo leer.", "Não pôde ser lido.", "Nie można odczytać.", "Не удалось прочитать." } },
            { "diag_log_none", new[] {
                "Not created yet (created on first LFS launch).",
                "Henüz oluşmamış (oyun en az bir kez açıldığında oluşur).",
                "Noch nicht erstellt (erst beim ersten LFS-Start).",
                "Pas encore créé (au premier lancement de LFS).",
                "Aún no existe (se crea al abrir LFS).",
                "Ainda não criado (criado ao abrir o LFS).",
                "Jeszcze nie utworzony (powstanie po starcie LFS).",
                "Ещё не создан (появится после запуска LFS)." } }
        };

        public static string Normalize(string code)
        {
            if (String.IsNullOrEmpty(code)) return "en";
            string c = code.Trim().ToLowerInvariant();
            if (c == "tr") return "tr";
            if (c == "de") return "de";
            if (c == "fr") return "fr";
            if (c == "es") return "es";
            if (c == "pt" || c == "pt-br" || c == "pt_br") return "pt-BR";
            if (c == "pl") return "pl";
            if (c == "ru") return "ru";
            return "en";
        }

        public static int IndexOf(string code)
        {
            string norm = Normalize(code);
            for (int i = 0; i < SupportedCodes.Length; i++)
                if (SupportedCodes[i] == norm) return i;
            return 0;
        }

        public static string DetectSystemLanguage()
        {
            try
            {
                string two = CultureInfo.CurrentUICulture.TwoLetterISOLanguageName.ToLowerInvariant();
                if (two == "tr" || two == "de" || two == "fr" || two == "es" || two == "pl" || two == "ru")
                    return two;
                if (two == "pt")
                    return "pt-BR";
            }
            catch { }
            return "en";
        }

        public static string T(string lang, string key)
        {
            string[] row;
            if (!Table.TryGetValue(key, out row))
                return key;
            int idx = IndexOf(lang);
            return (idx >= 0 && idx < row.Length && !String.IsNullOrEmpty(row[idx])) ? row[idx] : row[0];
        }
    }
    public enum InstallOutcome
    {
        Installed,
        Updated,
        AlreadyInstalled,
        Repaired,
        Uninstalled
    }

    public sealed class InstallResult
    {
        public InstallOutcome Outcome;
        public string BackupDirectory;
        public string BuildVersion;
        public string Message;
    }

    public enum DiagnosticStatus
    {
        Ok,
        Warning,
        Error
    }

    public sealed class DiagnosticItem
    {
        public DiagnosticStatus Status;
        public string Label;
        public string Detail;
    }

    public sealed class DiagnosticReport
    {
        public string GameDirectory;
        public string BuildVersion;
        public string LogPath;
        public string LogTail;
        public bool CanRepair;
        public readonly List<DiagnosticItem> Items = new List<DiagnosticItem>();

        public string FormatSummary(bool english)
        {
            return FormatSummary(english ? "en" : "tr");
        }

        public string FormatSummary(string lang)
        {
            var sb = new StringBuilder();
            sb.AppendLine(SetupLocale.T(lang, "folder_prefix") + GameDirectory);
            sb.AppendLine();
            for (int i = 0; i < Items.Count; i++)
            {
                DiagnosticItem item = Items[i];
                string tag = item.Status == DiagnosticStatus.Ok ? "[OK] "
                    : (item.Status == DiagnosticStatus.Warning ? SetupLocale.T(lang, "diag_warn_tag")
                    : SetupLocale.T(lang, "diag_err_tag"));
                sb.Append(tag).Append(item.Label).Append(": ").AppendLine(item.Detail);
            }
            if (!String.IsNullOrEmpty(LogTail))
            {
                sb.AppendLine();
                sb.AppendLine(SetupLocale.T(lang, "diag_log_hdr"));
                sb.AppendLine(LogTail);
            }
            return sb.ToString();
        }
    }

    public sealed class PayloadProvider
    {
        private readonly Func<string, byte[]> reader;

        public PayloadProvider(Func<string, byte[]> reader)
        {
            if (reader == null)
                throw new ArgumentNullException("reader");
            this.reader = reader;
        }

        public byte[] ReadBytes(string name)
        {
            byte[] data = reader(name);
            if (data == null || data.Length == 0)
                throw new InvalidOperationException("Missing setup payload: " + name);
            return data;
        }

        public byte[] TryReadBytes(string name)
        {
            return reader(name);
        }

        public static PayloadProvider FromDirectory(string directory)
        {
            string fullRoot = Path.GetFullPath(directory);
            return new PayloadProvider(delegate(string name)
            {
                string direct = Path.Combine(fullRoot, name);
                if (File.Exists(direct))
                    return File.ReadAllBytes(direct);
                string inTools = Path.Combine(Path.Combine(fullRoot, "tools"), name);
                if (File.Exists(inTools))
                    return File.ReadAllBytes(inTools);
                return null;
            });
        }
    }

    internal sealed class InstallationRecord
    {
        internal string GameDirectory = "";
        internal string BackupDirectory = "";
        internal bool ScriptChanged;
        internal bool OutSimChanged;
        internal string InstalledHash = "";
        internal string PreviousHash = "";
        internal string Loader = "";
        internal bool HasLoader;
        internal bool HasScriptChanged;

        internal string ToJson()
        {
            var sb = new StringBuilder();
            sb.AppendLine("{");
            sb.Append("  \"GameDirectory\": \"").Append(EscapeJson(GameDirectory)).AppendLine("\",");
            sb.Append("  \"BackupDirectory\": \"").Append(EscapeJson(BackupDirectory)).AppendLine("\",");
            sb.Append("  \"ScriptChanged\": ").Append(ScriptChanged ? "true" : "false").AppendLine(",");
            sb.Append("  \"OutSimChanged\": ").Append(OutSimChanged ? "true" : "false").AppendLine(",");
            sb.Append("  \"InstalledHash\": \"").Append(EscapeJson(InstalledHash)).AppendLine("\",");
            sb.Append("  \"PreviousHash\": \"").Append(EscapeJson(PreviousHash)).AppendLine("\",");
            sb.Append("  \"Loader\": \"").Append(EscapeJson(Loader)).AppendLine("\"");
            sb.Append("}");
            return sb.ToString();
        }

        private static string EscapeJson(string s)
        {
            if (s == null) return "";
            var sb = new StringBuilder(s.Length + 8);
            for (int i = 0; i < s.Length; i++)
            {
                char c = s[i];
                if (c == '\\') sb.Append("\\\\");
                else if (c == '"') sb.Append("\\\"");
                else if (c == '\r') sb.Append("\\r");
                else if (c == '\n') sb.Append("\\n");
                else if (c == '\t') sb.Append("\\t");
                else if (c < 0x20) sb.AppendFormat(CultureInfo.InvariantCulture, "\\u{0:x4}", (int)c);
                else sb.Append(c);
            }
            return sb.ToString();
        }

        internal static InstallationRecord ParseJson(string json)
        {
            if (String.IsNullOrWhiteSpace(json))
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            int idx = 0;
            SkipWs(json, ref idx);
            if (idx >= json.Length || json[idx] != '{')
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            idx++;
            var rec = new InstallationRecord();
            SkipWs(json, ref idx);
            while (idx < json.Length && json[idx] != '}')
            {
                string key = ReadJsonString(json, ref idx);
                SkipWs(json, ref idx);
                if (idx >= json.Length || json[idx] != ':')
                    throw new InvalidOperationException("Invalid LfsPad installation record.");
                idx++;
                SkipWs(json, ref idx);
                if (String.Equals(key, "ScriptChanged", StringComparison.Ordinal))
                {
                    rec.ScriptChanged = ReadJsonBool(json, ref idx);
                    rec.HasScriptChanged = true;
                }
                else if (String.Equals(key, "OutSimChanged", StringComparison.Ordinal))
                {
                    rec.OutSimChanged = ReadJsonBool(json, ref idx);
                }
                else
                {
                    string val = ReadJsonString(json, ref idx);
                    if (String.Equals(key, "GameDirectory", StringComparison.Ordinal)) rec.GameDirectory = val;
                    else if (String.Equals(key, "BackupDirectory", StringComparison.Ordinal)) rec.BackupDirectory = val;
                    else if (String.Equals(key, "InstalledHash", StringComparison.Ordinal)) rec.InstalledHash = val;
                    else if (String.Equals(key, "PreviousHash", StringComparison.Ordinal)) rec.PreviousHash = val;
                    else if (String.Equals(key, "Loader", StringComparison.Ordinal))
                    {
                        rec.Loader = val;
                        rec.HasLoader = true;
                    }
                    else
                    {
                        // Ignore extra string fields if any
                    }
                }
                SkipWs(json, ref idx);
                if (idx < json.Length && json[idx] == ',')
                {
                    idx++;
                    SkipWs(json, ref idx);
                    continue;
                }
                if (idx < json.Length && json[idx] == '}')
                    break;
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            }
            if (idx >= json.Length || json[idx] != '}')
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            return rec;
        }

        private static void SkipWs(string s, ref int idx)
        {
            while (idx < s.Length && Char.IsWhiteSpace(s[idx])) idx++;
        }

        private static bool ReadJsonBool(string s, ref int idx)
        {
            if (idx + 4 <= s.Length && String.Compare(s, idx, "true", 0, 4, StringComparison.Ordinal) == 0)
            {
                idx += 4;
                return true;
            }
            if (idx + 5 <= s.Length && String.Compare(s, idx, "false", 0, 5, StringComparison.Ordinal) == 0)
            {
                idx += 5;
                return false;
            }
            throw new InvalidOperationException("Invalid LfsPad installation record.");
        }

        private static string ReadJsonString(string s, ref int idx)
        {
            if (idx >= s.Length || s[idx] != '"')
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            idx++;
            var sb = new StringBuilder();
            while (idx < s.Length)
            {
                char c = s[idx++];
                if (c == '"')
                    return sb.ToString();
                if (c == '\\')
                {
                    if (idx >= s.Length)
                        throw new InvalidOperationException("Invalid LfsPad installation record.");
                    char e = s[idx++];
                    if (e == '"' || e == '\\' || e == '/') sb.Append(e);
                    else if (e == 'b') sb.Append('\b');
                    else if (e == 'f') sb.Append('\f');
                    else if (e == 'n') sb.Append('\n');
                    else if (e == 'r') sb.Append('\r');
                    else if (e == 't') sb.Append('\t');
                    else if (e == 'u' && idx + 4 <= s.Length)
                    {
                        int code;
                        if (!Int32.TryParse(s.Substring(idx, 4), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                            throw new InvalidOperationException("Invalid LfsPad installation record.");
                        sb.Append((char)code);
                        idx += 4;
                    }
                    else
                        throw new InvalidOperationException("Invalid LfsPad installation record.");
                }
                else
                {
                    sb.Append(c);
                }
            }
            throw new InvalidOperationException("Invalid LfsPad installation record.");
        }
    }

    public static class LfsPadInstaller
    {
        private sealed class GameText
        {
            internal string Text;
            internal Encoding Encoding;
        }

        private sealed class LoadedInstallation
        {
            internal InstallationRecord Record;
            internal string CurrentHash;
            internal bool Legacy;
        }

        private static readonly Regex Hex64Regex = new Regex("^[A-Fa-f0-9]{64}$", RegexOptions.Compiled);
        private static readonly Regex InSimLineRegex = new Regex(
            @"(?im)^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*/insim(?=[ \t\r\n]|$)([^\r\n]*)",
            RegexOptions.Compiled);
        private static readonly Regex InSimArgsRegex = new Regex(
            @"^[ \t]*([0-9]+)[ \t]*(?://.*)?$",
            RegexOptions.Compiled);
        private static readonly Regex GeneralHeaderRegex = new Regex(
            @"(?im)^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*\[General\][^\r\n]*(?:\r?\n|$)",
            RegexOptions.Compiled);
        private static readonly Regex AnySectionRegex = new Regex(
            @"(?m)^[ \t]*\[",
            RegexOptions.Compiled);
        private static readonly Regex GeneralKeySectionRegex = new Regex(
            @"^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*\[([^\]]+)\]",
            RegexOptions.Compiled);
        private static readonly Regex OwnedInSimRemovalRegex = new Regex(
            @"(?m)^// LfsPad state connection\r?\n/insim [0-9]{1,5}(?:\r?\n|$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimModeZeroRegex = new Regex(
            @"(?im)^OutSim Mode[ \t]+0[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimDelayRegex = new Regex(
            @"(?im)^OutSim Delay[ \t]+\d+[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimEmptyIpRegex = new Regex(
            @"(?im)^OutSim IP(?:[ \t]+0\.0\.0\.0)?[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimPortZeroRegex = new Regex(
            @"(?im)^OutSim Port[ \t]+0[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimOptsZeroRegex = new Regex(
            @"(?im)^OutSim Opts[ \t]+0[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimModeTwoRegex = new Regex(
            @"(?im)^OutSim Mode[ \t]+2[ \t]*(?=\r?$)",
            RegexOptions.Compiled);

        public static string EnableDefaultOutSim(string text)
        {
            if (String.IsNullOrEmpty(text) || !OutSimModeZeroRegex.IsMatch(text))
                return text;
            string updated = OutSimModeZeroRegex.Replace(text, "OutSim Mode 2");
            updated = OutSimDelayRegex.Replace(updated, "OutSim Delay 1");
            updated = OutSimEmptyIpRegex.Replace(updated, "OutSim IP 127.0.0.1");
            updated = OutSimPortZeroRegex.Replace(updated, "OutSim Port 30001");
            updated = OutSimOptsZeroRegex.Replace(updated, "OutSim Opts 1ff");
            return updated;
        }

        public static string DisableOwnedOutSim(string text)
        {
            if (String.IsNullOrEmpty(text))
                return text;
            return OutSimModeTwoRegex.Replace(text, "OutSim Mode 0");
        }

        private static string Msg(string lang, string key)
        {
            return SetupLocale.T(lang, key);
        }

        public static string DetectGameBuild(string gameDirectory)
        {
            if (String.IsNullOrWhiteSpace(gameDirectory))
                return null;
            try
            {
                string exePath = Path.Combine(gameDirectory, "LFS.exe");
                if (!File.Exists(exePath))
                    return null;
                string hash = Sha256Hex(exePath);
                for (int i = 0; i < SupportedBuilds.All.Length; i++)
                {
                    if (String.Equals(SupportedBuilds.All[i].Hash, hash, StringComparison.OrdinalIgnoreCase))
                        return SupportedBuilds.All[i].Version;
                }
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
            return null;
        }

        internal static string Sha256Hex(string filePath)
        {
            using (var sha = SHA256.Create())
            using (var fs = File.Open(filePath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            {
                return BitConverter.ToString(sha.ComputeHash(fs)).Replace("-", "");
            }
        }

        internal static string Sha256HexBytes(byte[] bytes)
        {
            using (var sha = SHA256.Create())
            {
                return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", "");
            }
        }

        public static void AssertSafePath(string path, bool expectDirectory)
        {
            string current = Path.GetFullPath(path);
            bool expectDir = expectDirectory;
            while (!String.IsNullOrEmpty(current))
            {
                try
                {
                    FileAttributes attr = File.GetAttributes(current);
                    if ((attr & FileAttributes.ReparsePoint) != 0)
                        throw new InvalidOperationException("Reparse point in installation path: " + current);
                    bool isDir = (attr & FileAttributes.Directory) != 0;
                    if (isDir != expectDir)
                        throw new InvalidOperationException("Unexpected file type: " + current);
                }
                catch (FileNotFoundException) { }
                catch (DirectoryNotFoundException) { }
                expectDir = true;
                current = Path.GetDirectoryName(current);
            }
        }

        public static void AssertWin32Dll(string dllPath)
        {
            using (var fs = File.OpenRead(dllPath))
            using (var reader = new BinaryReader(fs))
            {
                if (fs.Length < 64 || reader.ReadUInt16() != 0x5A4D)
                    throw new InvalidOperationException("Package DLL is invalid.");
                fs.Position = 60;
                int peOffset = reader.ReadInt32();
                if (peOffset < 64 || peOffset > fs.Length - 26)
                    throw new InvalidOperationException("Package DLL is invalid.");
                fs.Position = peOffset;
                if (reader.ReadUInt32() != 0x4550 || reader.ReadUInt16() != 0x014C)
                    throw new InvalidOperationException("Package must contain a 32-bit Windows DLL.");
                fs.Position = peOffset + 22;
                ushort chars = reader.ReadUInt16();
                ushort optMagic = reader.ReadUInt16();
                if ((chars & 0x2000) == 0 || optMagic != 0x010B)
                    throw new InvalidOperationException("Package must contain a 32-bit Windows DLL.");
            }
        }

        private static FileStream OpenInstallationLock(string root, string lang)
        {
            if (String.IsNullOrEmpty(root) || !Directory.Exists(root))
                throw new InvalidOperationException(Msg(lang, "err_no_dir"));
            AssertSafePath(root, true);
            string lockPath = Path.Combine(root, ".LfsPad-operation.lock");
            AssertSafePath(lockPath, false);
            var lockStream = new FileStream(lockPath, FileMode.OpenOrCreate, FileAccess.ReadWrite,
                FileShare.None, 1, FileOptions.DeleteOnClose);
            try
            {
                string expectedExe = Path.Combine(root, "LFS.exe");
                Process[] games = Process.GetProcessesByName("LFS");
                for (int i = 0; i < games.Length; i++)
                {
                    using (games[i])
                    {
                        string procPath = null;
                        try { procPath = games[i].MainModule.FileName; }
                        catch { }
                        if (String.IsNullOrEmpty(procPath) ||
                            String.Equals(procPath, expectedExe, StringComparison.OrdinalIgnoreCase))
                        {
                            throw new InvalidOperationException(Msg(lang, "err_running"));
                        }
                    }
                }
                string[] checkedFiles = new[]
                {
                    "LFS.exe",
                    "dxgi.dll",
                    "LfsPad.ini",
                    "cfg.txt",
                    @"data\script\autoexec.lfs",
                    @"addons\LfsPad\installation.json"
                };
                for (int i = 0; i < checkedFiles.Length; i++)
                    AssertSafePath(Path.Combine(root, checkedFiles[i]), false);
                return lockStream;
            }
            catch
            {
                lockStream.Dispose();
                throw;
            }
        }

        private static GameText ReadGameText(string filePath)
        {
            Encoding enc = Encoding.GetEncoding(28591);
            byte[] bytes = File.Exists(filePath) ? File.ReadAllBytes(filePath) : new byte[0];
            if (bytes.Length >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
                enc = Encoding.Unicode;
            else if (bytes.Length >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
                enc = Encoding.BigEndianUnicode;
            string text = bytes.Length > 0 ? enc.GetString(bytes) : "";
            return new GameText { Text = text, Encoding = enc };
        }

        private static int? GetStartupInSimPort(string text, string lang)
        {
            MatchCollection matches = InSimLineRegex.Matches(text);
            int? port = null;
            for (int i = 0; i < matches.Count; i++)
            {
                string args = matches[i].Groups[1].Value;
                Match m = InSimArgsRegex.Match(args);
                int candidate;
                if (!m.Success || !Int32.TryParse(m.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out candidate) ||
                    candidate < 1 || candidate > 65535)
                {
                    throw new InvalidOperationException(Msg(lang, "err_bad_insim"));
                }
                port = candidate;
            }
            return port;
        }

        private static string SetLfsPadInSimPort(string text, int port)
        {
            string line = "InSimPort=" + port.ToString(CultureInfo.InvariantCulture);
            Match eolMatch = Regex.Match(text, @"\r?\n");
            string eol = eolMatch.Success ? eolMatch.Value : Environment.NewLine;
            Match general = GeneralHeaderRegex.Match(text);
            if (!general.Success)
            {
                if (port == 29999)
                    return text;
                if (text.Length > 0 && !text.EndsWith("\n", StringComparison.Ordinal))
                    text += eol;
                return text + "[General]" + eol + line + eol;
            }
            int offset = general.Index + general.Length;
            string remaining = text.Substring(offset);
            Match next = AnySectionRegex.Match(remaining);
            int bodyLength = next.Success ? next.Index : remaining.Length;
            string body = remaining.Substring(0, bodyLength);
            Regex keyPattern = new Regex(@"(?im)^[ \t]*InSimPort[ \t]*=[^\r\n]*");
            if (keyPattern.IsMatch(body))
            {
                body = keyPattern.Replace(body, line, 1);
            }
            else if (port != 29999)
            {
                if (!general.Value.EndsWith("\n", StringComparison.Ordinal))
                    line = eol + line;
                body = line + eol + body;
            }
            return text.Substring(0, offset) + body + remaining.Substring(bodyLength);
        }

        private static int GetLfsPadGeneralInt(string root, string key, int defaultValue)
        {
            string iniPath = Path.Combine(root, "LfsPad.ini");
            AssertSafePath(iniPath, false);
            bool inGeneral = false;
            Regex keyPattern = new Regex(@"^[ \t]*" + Regex.Escape(key) + @"[ \t]*=[ \t]*([+-]?[0-9]+)", RegexOptions.IgnoreCase);
            string[] lines = Regex.Split(ReadGameText(iniPath).Text, @"\r?\n");
            for (int i = 0; i < lines.Length; i++)
            {
                string line = lines[i];
                Match sec = GeneralKeySectionRegex.Match(line);
                if (sec.Success)
                {
                    if (inGeneral)
                        break;
                    inGeneral = String.Equals(sec.Groups[1].Value, "General", StringComparison.OrdinalIgnoreCase);
                }
                if (inGeneral)
                {
                    Match valMatch = keyPattern.Match(line);
                    if (valMatch.Success)
                    {
                        int parsed;
                        return Int32.TryParse(valMatch.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out parsed)
                            ? parsed : 0;
                    }
                }
            }
            return defaultValue;
        }

        private static string NewBackupFolder(string root, string prefix)
        {
            string name = (prefix ?? "") + DateTime.Now.ToString("yyyyMMdd-HHmmss", CultureInfo.InvariantCulture) +
                "-" + Guid.NewGuid().ToString("N");
            string backup = Path.Combine(root, @"addons\LfsPad\backups\" + name);
            AssertSafePath(backup, true);
            Directory.CreateDirectory(backup);
            return Path.GetFullPath(backup);
        }

        private static void SetInstallationFile(string staged, string destination)
        {
            if (File.Exists(destination))
            {
                string backup = Path.Combine(Path.GetDirectoryName(staged), Guid.NewGuid().ToString("N") + ".old");
                File.Replace(staged, destination, backup);
            }
            else
            {
                File.Move(staged, destination);
            }
        }

        private static void SetInstallationFiles(string root, string backup,
            List<KeyValuePair<string, string>> changes, bool newLoader)
        {
            var applied = new List<string>();
            try
            {
                for (int i = 0; i < changes.Count; i++)
                {
                    string relative = changes[i].Key;
                    string staged = changes[i].Value;
                    string destination = Path.Combine(root, relative);
                    string saved = Path.Combine(Path.Combine(backup, "before"), relative);
                    AssertSafePath(destination, false);
                    string destDir = Path.GetDirectoryName(destination);
                    if (!String.IsNullOrEmpty(destDir))
                        Directory.CreateDirectory(destDir);
                    if (newLoader && String.Equals(relative, "dxgi.dll", StringComparison.OrdinalIgnoreCase))
                    {
                        File.Move(staged, destination);
                    }
                    else if (File.Exists(destination))
                    {
                        string savedDir = Path.GetDirectoryName(saved);
                        if (!String.IsNullOrEmpty(savedDir))
                            Directory.CreateDirectory(savedDir);
                        if (staged != null)
                            File.Replace(staged, destination, saved);
                        else
                            File.Move(destination, saved);
                    }
                    else if (staged != null)
                    {
                        File.Move(staged, destination);
                    }
                    else
                    {
                        continue;
                    }
                    applied.Add(relative);
                }
            }
            catch
            {
                for (int i = applied.Count - 1; i >= 0; i--)
                {
                    string relative = applied[i];
                    string destination = Path.Combine(root, relative);
                    string saved = Path.Combine(Path.Combine(backup, "before"), relative);
                    try
                    {
                        if (File.Exists(saved))
                            SetInstallationFile(saved, destination);
                        else if (File.Exists(destination))
                            File.Delete(destination);
                    }
                    catch { }
                }
                throw;
            }
        }

        private static void RemoveOldBackups(string root, string keepBackupDirectory, int maxUpdateBackups)
        {
            string backupsDir = Path.Combine(root, @"addons\LfsPad\backups");
            if (!Directory.Exists(backupsDir))
                return;
            AssertSafePath(backupsDir, true);
            string keep = !String.IsNullOrEmpty(keepBackupDirectory)
                ? Path.GetFullPath(keepBackupDirectory).TrimEnd('\\') : "";
            var candidates = new List<DirectoryInfo>();
            string[] dirs = Directory.GetDirectories(backupsDir);
            for (int i = 0; i < dirs.Length; i++)
            {
                var info = new DirectoryInfo(dirs[i]);
                if ((info.Attributes & FileAttributes.ReparsePoint) != 0)
                    continue;
                if (!Regex.IsMatch(info.Name, @"^(update|worker|repair)-"))
                    continue;
                string full = Path.GetFullPath(info.FullName).TrimEnd('\\');
                if (!String.IsNullOrEmpty(keep) && String.Equals(full, keep, StringComparison.OrdinalIgnoreCase))
                    continue;
                candidates.Add(info);
            }
            if (candidates.Count <= maxUpdateBackups)
                return;
            candidates.Sort(delegate(DirectoryInfo a, DirectoryInfo b)
            {
                int cmp = b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc);
                return cmp != 0 ? cmp : String.CompareOrdinal(b.Name, a.Name);
            });
            for (int i = maxUpdateBackups; i < candidates.Count; i++)
            {
                try
                {
                    AssertSafePath(candidates[i].FullName, true);
                    Directory.Delete(candidates[i].FullName, true);
                }
                catch { }
            }
        }

        private static void AddUpdateWorkerChanges(string root, PayloadProvider payload, string backup,
            List<KeyValuePair<string, string>> changes)
        {
            byte[] updateScript = payload.TryReadBytes("update.ps1");
            if (updateScript == null)
                return;
            string target = Path.Combine(root, @"addons\LfsPad\update");
            AssertSafePath(target, true);
            Directory.CreateDirectory(target);
            string[] files = new[] { "install-common.ps1", "install.ps1", "update.ps1" };
            for (int i = 0; i < files.Length; i++)
            {
                string name = files[i];
                byte[] content = payload.ReadBytes(name);
                string staged = Path.Combine(backup, name + ".new");
                File.WriteAllBytes(staged, content);
                changes.Add(new KeyValuePair<string, string>(@"addons\LfsPad\update\" + name, staged));
            }
        }

        private static LoadedInstallation ReadInstallation(string root, string manifestPath, bool migrate)
        {
            string raw = File.ReadAllText(manifestPath, Encoding.UTF8);
            InstallationRecord record = InstallationRecord.ParseJson(raw);
            if (!String.Equals(record.GameDirectory, root, StringComparison.OrdinalIgnoreCase) ||
                !Hex64Regex.IsMatch(record.InstalledHash) ||
                (!String.IsNullOrEmpty(record.PreviousHash) && !Hex64Regex.IsMatch(record.PreviousHash)) ||
                !record.HasScriptChanged)
            {
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            }
            string backup = Path.GetFullPath(record.BackupDirectory);
            string backupParent = Path.Combine(root, @"addons\LfsPad\backups");
            if (!String.Equals(Path.GetDirectoryName(backup), backupParent, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("Unexpected backup location.");
            AssertSafePath(backup, true);
            if (!Directory.Exists(backup))
                throw new InvalidOperationException("Installation backup directory is missing.");
            record.BackupDirectory = backup;
            if (String.Equals(record.Loader, "dxgi", StringComparison.Ordinal))
            {
                string dxgiPath = Path.Combine(root, "dxgi.dll");
                string currentHash = File.Exists(dxgiPath) ? Sha256Hex(dxgiPath) : "";
                if (!String.Equals(currentHash, record.InstalledHash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("Installed LfsPad does not match the installation record.");
                return new LoadedInstallation { Record = record, CurrentHash = currentHash, Legacy = false };
            }
            if (record.HasLoader)
                throw new InvalidOperationException("Unknown LfsPad loader in installation record.");
            string directInput = Path.Combine(root, "dinput8.dll");
            string previous = Path.Combine(root, "LfsPad.previous.dll");
            AssertSafePath(directInput, false);
            AssertSafePath(previous, false);
            string previousHash = File.Exists(previous) ? Sha256Hex(previous) : "";
            if (!String.Equals(previousHash, record.PreviousHash, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("The chained DLL changed.");
            if (!String.IsNullOrEmpty(record.PreviousHash))
            {
                string original = Path.Combine(backup, "dinput8.dll");
                AssertSafePath(original, false);
                if (!String.Equals(Sha256Hex(original), record.PreviousHash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("The backed-up DLL changed.");
            }
            string currentDiHash = File.Exists(directInput) ? Sha256Hex(directInput) : "";
            if (!String.Equals(currentDiHash, record.InstalledHash, StringComparison.OrdinalIgnoreCase) &&
                !String.Equals(currentDiHash, previousHash, StringComparison.OrdinalIgnoreCase))
            {
                string productName = "";
                try { productName = FileVersionInfo.GetVersionInfo(directInput).ProductName ?? ""; }
                catch { }
                if (!migrate || (!String.IsNullOrEmpty(currentDiHash) &&
                    !String.Equals(productName, "RFS - Live for Speed role-play mod", StringComparison.Ordinal)))
                {
                    throw new InvalidOperationException("Installed LfsPad does not match the installation record.");
                }
                if (!String.IsNullOrEmpty(currentDiHash))
                    AssertWin32Dll(directInput);
            }
            return new LoadedInstallation { Record = record, CurrentHash = currentDiHash, Legacy = true };
        }

        private static bool ContainsAsciiMarker(byte[] haystack, byte[] needle)
        {
            if (haystack == null || needle == null || needle.Length == 0 || haystack.Length < needle.Length)
                return false;
            int limit = haystack.Length - needle.Length;
            for (int i = 0; i <= limit; i++)
            {
                if (haystack[i] != needle[0])
                    continue;
                int j = 1;
                while (j < needle.Length && haystack[i + j] == needle[j])
                    j++;
                if (j == needle.Length)
                    return true;
            }
            return false;
        }

        private static bool IsLikelyLfsPadOrEmpty(string dxgiPath, string manifestPath, string payloadHash)
        {
            if (!File.Exists(dxgiPath))
                return true;
            string diskHash = "";
            try
            {
                AssertWin32Dll(dxgiPath);
                diskHash = Sha256Hex(dxgiPath);
            }
            catch { return false; }
            if (!String.IsNullOrEmpty(payloadHash) &&
                String.Equals(diskHash, payloadHash, StringComparison.OrdinalIgnoreCase))
                return true;
            if (File.Exists(manifestPath))
            {
                try
                {
                    InstallationRecord rec = InstallationRecord.ParseJson(File.ReadAllText(manifestPath, Encoding.UTF8));
                    if (!String.IsNullOrEmpty(rec.InstalledHash) &&
                        String.Equals(diskHash, rec.InstalledHash, StringComparison.OrdinalIgnoreCase))
                        return true;
                }
                catch { }
            }
            try
            {
                string prod = FileVersionInfo.GetVersionInfo(dxgiPath).ProductName ?? "";
                if (prod.IndexOf("LfsPad", StringComparison.OrdinalIgnoreCase) >= 0)
                    return true;
            }
            catch { }
            try
            {
                var info = new FileInfo(dxgiPath);
                if (info.Length <= 16L * 1024L * 1024L)
                {
                    byte[] bytes = File.ReadAllBytes(dxgiPath);
                    if (ContainsAsciiMarker(bytes, Encoding.Unicode.GetBytes("LfsPad.ini")) ||
                        ContainsAsciiMarker(bytes, Encoding.ASCII.GetBytes("LfsPad.ini")))
                        return true;
                }
            }
            catch { }
            return false;
        }

        public static InstallResult InstallOrUpdate(string gameDirectory, PayloadProvider payload,
            bool english, bool repairMode)
        {
            return InstallOrUpdate(gameDirectory, payload, english ? "en" : "tr", repairMode);
        }

        public static InstallResult InstallOrUpdate(string gameDirectory, PayloadProvider payload,
            string lang, bool repairMode)
        {
            if (payload == null)
                throw new ArgumentNullException("payload");
            lang = SetupLocale.Normalize(lang);
            string root = Path.GetFullPath(gameDirectory).TrimEnd('\\');
            using (OpenInstallationLock(root, lang))
            {
                string exePath = Path.Combine(root, "LFS.exe");
                if (!File.Exists(exePath))
                    throw new InvalidOperationException(Msg(lang, "err_no_lfs"));
                string buildVersion = DetectGameBuild(root);
                if (buildVersion == null)
                    throw new InvalidOperationException(String.Format(CultureInfo.InvariantCulture,
                        Msg(lang, "err_unsupported_build"), SupportedBuilds.Summary));

                byte[] dllBytes = payload.ReadBytes("dxgi.dll");
                byte[] iniBytes = payload.ReadBytes("LfsPad.ini");
                string stagingTemp = Path.Combine(Path.GetTempPath(), "LfsPadVerify-" + Guid.NewGuid().ToString("N"));
                string tempDll = Path.Combine(stagingTemp, "dxgi.dll");
                string newHash;
                Directory.CreateDirectory(stagingTemp);
                try
                {
                    File.WriteAllBytes(tempDll, dllBytes);
                    AssertWin32Dll(tempDll);
                    newHash = Sha256Hex(tempDll);
                }
                finally
                {
                    try
                    {
                        if (File.Exists(tempDll)) File.Delete(tempDll);
                        if (Directory.Exists(stagingTemp)) Directory.Delete(stagingTemp);
                    }
                    catch { }
                }

                const string manifestRel = @"addons\LfsPad\installation.json";
                const string autoexecRel = @"data\script\autoexec.lfs";
                string manifestPath = Path.Combine(root, manifestRel);
                string autoexecPath = Path.Combine(root, autoexecRel);
                string dxgiDest = Path.Combine(root, "dxgi.dll");
                bool update = File.Exists(manifestPath);

                var changes = new List<KeyValuePair<string, string>>();
                LoadedInstallation existing = null;
                InstallationRecord old = null;
                bool newLoader = true;
                bool scriptChanged = false;
                int port = 29999;
                GameText scriptFile = null;

                if (update && !repairMode)
                {
                    existing = ReadInstallation(root, manifestPath, true);
                    old = existing.Record;
                    newLoader = existing.Legacy;
                    scriptFile = ReadGameText(autoexecPath);
                    if (GetStartupInSimPort(scriptFile.Text, lang) == null)
                    {
                        port = GetLfsPadGeneralInt(root, "InSimPort", 29999);
                        if (port < 1 || port > 65535) port = 29999;
                        scriptChanged = true;
                    }
                }
                else if (update && repairMode)
                {
                    try
                    {
                        existing = ReadInstallation(root, manifestPath, true);
                        old = existing.Record;
                        newLoader = existing.Legacy;
                    }
                    catch
                    {
                        existing = null;
                        old = null;
                        try
                        {
                            InstallationRecord parsed = InstallationRecord.ParseJson(File.ReadAllText(manifestPath, Encoding.UTF8));
                            if (String.Equals(parsed.GameDirectory, root, StringComparison.OrdinalIgnoreCase))
                                old = parsed;
                        }
                        catch { }
                        newLoader = !File.Exists(dxgiDest);
                        if (!IsLikelyLfsPadOrEmpty(dxgiDest, manifestPath, newHash))
                        {
                            throw new InvalidOperationException(Msg(lang, "err_other_dxgi"));
                        }
                    }
                    scriptFile = ReadGameText(autoexecPath);
                    int? foundPort = GetStartupInSimPort(scriptFile.Text, lang);
                    if (foundPort.HasValue)
                    {
                        port = foundPort.Value;
                    }
                    else
                    {
                        port = File.Exists(Path.Combine(root, "LfsPad.ini"))
                            ? GetLfsPadGeneralInt(root, "InSimPort", 29999)
                            : 29999;
                        if (port < 1 || port > 65535) port = 29999;
                        scriptChanged = true;
                    }
                }
                else
                {
                    if (File.Exists(Path.Combine(root, "LfsPad.previous.dll")) && !repairMode)
                        throw new InvalidOperationException("LfsPad.previous.dll exists without an installation record.");
                    newLoader = !File.Exists(dxgiDest);
                    if (File.Exists(dxgiDest) && (!repairMode || !IsLikelyLfsPadOrEmpty(dxgiDest, manifestPath, newHash)))
                    {
                        throw new InvalidOperationException(Msg(lang, "err_other_dxgi"));
                    }
                    scriptFile = ReadGameText(autoexecPath);
                    int? foundPort = GetStartupInSimPort(scriptFile.Text, lang);
                    scriptChanged = foundPort == null;
                    port = foundPort.HasValue ? foundPort.Value : 29999;
                }

                if (newLoader && File.Exists(dxgiDest))
                {
                    throw new InvalidOperationException(Msg(lang, "err_other_dxgi"));
                }

                string cfgPath = Path.Combine(root, "cfg.txt");
                GameText cfgFile = null;
                string cfgUpdated = null;
                bool outSimChanged = false;
                if (File.Exists(cfgPath))
                {
                    cfgFile = ReadGameText(cfgPath);
                    cfgUpdated = EnableDefaultOutSim(cfgFile.Text);
                    outSimChanged = !String.Equals(cfgUpdated, cfgFile.Text, StringComparison.Ordinal);
                }

                if (update && !repairMode && existing != null && !newLoader && !scriptChanged && !outSimChanged &&
                    String.Equals(newHash, existing.CurrentHash, StringComparison.OrdinalIgnoreCase))
                {
                    string workerBackup = NewBackupFolder(root, "worker-");
                    AddUpdateWorkerChanges(root, payload, workerBackup, changes);
                    string returnedBackup = old.BackupDirectory;
                    if (changes.Count > 0)
                    {
                        SetInstallationFiles(root, workerBackup, changes, false);
                        returnedBackup = workerBackup;
                    }
                    else
                    {
                        try { if (Directory.Exists(workerBackup)) Directory.Delete(workerBackup, false); }
                        catch { }
                    }
                    RemoveOldBackups(root, old.BackupDirectory, 3);
                    return new InstallResult
                    {
                        Outcome = InstallOutcome.AlreadyInstalled,
                        BackupDirectory = returnedBackup,
                        BuildVersion = buildVersion,
                        Message = Msg(lang, "res_already")
                    };
                }

                string prefix = repairMode ? "repair-" : (update ? "update-" : "");
                string backup = NewBackupFolder(root, prefix);
                string stagedDll = Path.Combine(backup, "dxgi.new");
                File.WriteAllBytes(stagedDll, dllBytes);
                if (!String.Equals(Sha256Hex(stagedDll), newHash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("Install copy verification failed.");

                if (update && existing != null && existing.Legacy && old != null)
                {
                    if (String.Equals(existing.CurrentHash, old.InstalledHash, StringComparison.OrdinalIgnoreCase))
                    {
                        if (!String.IsNullOrEmpty(old.PreviousHash))
                        {
                            string restore = Path.Combine(backup, "dinput8.original");
                            File.Copy(Path.Combine(old.BackupDirectory, "dinput8.dll"), restore, true);
                            if (!String.Equals(Sha256Hex(restore), old.PreviousHash, StringComparison.OrdinalIgnoreCase))
                                throw new InvalidOperationException("Original DLL copy verification failed.");
                            changes.Add(new KeyValuePair<string, string>("dinput8.dll", restore));
                        }
                        else
                        {
                            changes.Add(new KeyValuePair<string, string>("dinput8.dll", null));
                        }
                    }
                    if (!String.IsNullOrEmpty(old.PreviousHash))
                        changes.Add(new KeyValuePair<string, string>("LfsPad.previous.dll", null));
                }
                changes.Add(new KeyValuePair<string, string>("dxgi.dll", stagedDll));

                string iniPath = Path.Combine(root, "LfsPad.ini");
                bool hasIni = File.Exists(iniPath);
                if (!update || repairMode)
                {
                    Encoding latin1 = Encoding.GetEncoding(28591);
                    GameText iniFile;
                    if (hasIni)
                    {
                        iniFile = ReadGameText(iniPath);
                    }
                    else
                    {
                        string text = latin1.GetString(iniBytes);
                        if (lang != "tr")
                            text = text.Replace("Language=tr", "Language=" + lang.ToLowerInvariant());
                        iniFile = new GameText { Text = text, Encoding = latin1 };
                    }
                    string updatedIni = SetLfsPadInSimPort(iniFile.Text, port);
                    if (!hasIni || !String.Equals(updatedIni, iniFile.Text, StringComparison.Ordinal))
                    {
                        string stagedIni = Path.Combine(backup, "ini.new");
                        File.WriteAllBytes(stagedIni, iniFile.Encoding.GetBytes(updatedIni));
                        changes.Add(new KeyValuePair<string, string>("LfsPad.ini", stagedIni));
                    }
                }

                if (scriptChanged)
                {
                    string cmd = "\r\n// LfsPad state connection\r\n/insim " +
                        port.ToString(CultureInfo.InvariantCulture) + "\r\n";
                    string autoexecDir = Path.GetDirectoryName(autoexecPath);
                    if (!String.IsNullOrEmpty(autoexecDir))
                        Directory.CreateDirectory(autoexecDir);
                    string stagedScript = Path.Combine(backup, "script.new");
                    File.WriteAllBytes(stagedScript, scriptFile.Encoding.GetBytes(scriptFile.Text + cmd));
                    changes.Add(new KeyValuePair<string, string>(autoexecRel, stagedScript));
                }

                if (outSimChanged)
                {
                    string stagedCfg = Path.Combine(backup, "cfg.new");
                    File.WriteAllBytes(stagedCfg, cfgFile.Encoding.GetBytes(cfgUpdated));
                    changes.Add(new KeyValuePair<string, string>("cfg.txt", stagedCfg));
                }

                string preservedBackup = backup;
                if (old != null && !String.IsNullOrEmpty(old.BackupDirectory))
                {
                    try
                    {
                        string b = Path.GetFullPath(old.BackupDirectory);
                        string backupParent = Path.Combine(root, @"addons\LfsPad\backups");
                        if (String.Equals(Path.GetDirectoryName(b), backupParent, StringComparison.OrdinalIgnoreCase) &&
                            Directory.Exists(b))
                            preservedBackup = b;
                    }
                    catch { }
                }
                var nextManifest = new InstallationRecord
                {
                    GameDirectory = root,
                    BackupDirectory = preservedBackup,
                    ScriptChanged = scriptChanged || (old != null && old.ScriptChanged),
                    OutSimChanged = outSimChanged || (old != null && old.OutSimChanged),
                    InstalledHash = newHash,
                    PreviousHash = "",
                    Loader = "dxgi"
                };
                string stagedManifest = Path.Combine(backup, "installation.new");
                File.WriteAllText(stagedManifest, nextManifest.ToJson(), Encoding.UTF8);
                changes.Add(new KeyValuePair<string, string>(manifestRel, stagedManifest));

                AddUpdateWorkerChanges(root, payload, backup, changes);
                SetInstallationFiles(root, backup, changes, newLoader);
                if (update || repairMode)
                    RemoveOldBackups(root, nextManifest.BackupDirectory, 3);

                InstallOutcome outcome = repairMode ? InstallOutcome.Repaired
                    : (update ? InstallOutcome.Updated : InstallOutcome.Installed);
                string message = repairMode
                    ? Msg(lang, "res_repaired")
                    : (update ? Msg(lang, "res_updated") : Msg(lang, "res_installed"));
                return new InstallResult
                {
                    Outcome = outcome,
                    BackupDirectory = backup,
                    BuildVersion = buildVersion,
                    Message = message
                };
            }
        }

        public static InstallResult Uninstall(string gameDirectory, bool english)
        {
            return Uninstall(gameDirectory, english ? "en" : "tr");
        }

        public static InstallResult Uninstall(string gameDirectory, string lang)
        {
            lang = SetupLocale.Normalize(lang);
            string root = Path.GetFullPath(gameDirectory).TrimEnd('\\');
            using (OpenInstallationLock(root, lang))
            {
                const string manifestRel = @"addons\LfsPad\installation.json";
                string manifestPath = Path.Combine(root, manifestRel);
                if (!File.Exists(manifestPath))
                    throw new InvalidOperationException(Msg(lang, "err_not_installed"));
                LoadedInstallation installation = ReadInstallation(root, manifestPath, false);
                InstallationRecord manifest = installation.Record;
                string backup = NewBackupFolder(root, "remove-");
                var changes = new List<KeyValuePair<string, string>>();
                if (installation.Legacy)
                {
                    if (String.Equals(installation.CurrentHash, manifest.InstalledHash, StringComparison.OrdinalIgnoreCase))
                    {
                        string restore = null;
                        if (!String.IsNullOrEmpty(manifest.PreviousHash))
                        {
                            restore = Path.Combine(backup, "dinput8.original");
                            File.Copy(Path.Combine(manifest.BackupDirectory, "dinput8.dll"), restore, true);
                            if (!String.Equals(Sha256Hex(restore), manifest.PreviousHash, StringComparison.OrdinalIgnoreCase))
                                throw new InvalidOperationException("Original DLL copy verification failed.");
                        }
                        changes.Add(new KeyValuePair<string, string>("dinput8.dll", restore));
                    }
                    if (!String.IsNullOrEmpty(manifest.PreviousHash))
                        changes.Add(new KeyValuePair<string, string>("LfsPad.previous.dll", null));
                }
                else
                {
                    changes.Add(new KeyValuePair<string, string>("dxgi.dll", null));
                }

                const string autoexecRel = @"data\script\autoexec.lfs";
                string scriptPath = Path.Combine(root, autoexecRel);
                if (manifest.ScriptChanged && File.Exists(scriptPath))
                {
                    GameText scriptFile = ReadGameText(scriptPath);
                    string clean = OwnedInSimRemovalRegex.Replace(scriptFile.Text, "");
                    if (!String.Equals(clean, scriptFile.Text, StringComparison.Ordinal))
                    {
                        string stagedClean = Path.Combine(backup, "autoexec.clean");
                        File.WriteAllBytes(stagedClean, scriptFile.Encoding.GetBytes(clean));
                        changes.Add(new KeyValuePair<string, string>(autoexecRel, stagedClean));
                    }
                }
                string cfgPath = Path.Combine(root, "cfg.txt");
                if (manifest.OutSimChanged && File.Exists(cfgPath))
                {
                    GameText cfgFile = ReadGameText(cfgPath);
                    string cleanCfg = DisableOwnedOutSim(cfgFile.Text);
                    if (!String.Equals(cleanCfg, cfgFile.Text, StringComparison.Ordinal))
                    {
                        string stagedCleanCfg = Path.Combine(backup, "cfg.clean");
                        File.WriteAllBytes(stagedCleanCfg, cfgFile.Encoding.GetBytes(cleanCfg));
                        changes.Add(new KeyValuePair<string, string>("cfg.txt", stagedCleanCfg));
                    }
                }
                changes.Add(new KeyValuePair<string, string>(manifestRel, null));
                SetInstallationFiles(root, backup, changes, false);

                string updateDir = Path.Combine(root, @"addons\LfsPad\update");
                if (Directory.Exists(updateDir))
                {
                    AssertSafePath(updateDir, true);
                    string[] files = Directory.GetFiles(updateDir);
                    for (int i = 0; i < files.Length; i++)
                    {
                        var info = new FileInfo(files[i]);
                        if ((info.Attributes & FileAttributes.ReparsePoint) != 0)
                            continue;
                        string n = info.Name;
                        if (n == "install-common.ps1" || n == "install.ps1" || n == "update.ps1" ||
                            n == "status.log" || n == "check.lock" ||
                            n.StartsWith("request-", StringComparison.OrdinalIgnoreCase))
                        {
                            AssertSafePath(info.FullName, false);
                            File.Delete(info.FullName);
                        }
                    }
                    if (Directory.GetFileSystemEntries(updateDir).Length == 0)
                        Directory.Delete(updateDir);
                }

                return new InstallResult
                {
                    Outcome = InstallOutcome.Uninstalled,
                    BackupDirectory = backup,
                    Message = Msg(lang, "res_uninstalled")
                };
            }
        }

        private static void ReplaceFileSafely(string staged, string destination, string backupPath)
        {
            if (File.Exists(destination))
                File.Replace(staged, destination, backupPath);
            else
                File.Move(staged, destination);
        }

        private static string ReadLogTail(string logPath, int maxBytes, int maxLines)
        {
            byte[] buffer;
            long startOffset;
            using (var fs = new FileStream(logPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            {
                long length = fs.Length;
                if (length <= 0)
                    return "";
                startOffset = Math.Max(0L, length - maxBytes);
                int toRead = (int)Math.Min(length - startOffset, maxBytes);
                buffer = new byte[toRead];
                fs.Position = startOffset;
                int offset = 0;
                while (offset < toRead)
                {
                    int read = fs.Read(buffer, offset, toRead - offset);
                    if (read <= 0)
                        break;
                    offset += read;
                }
                if (offset < toRead)
                    Array.Resize(ref buffer, offset);
            }
            string text = Encoding.UTF8.GetString(buffer).Replace("\r\n", "\n").Replace('\r', '\n');
            string[] lines = text.Split('\n');
            int first = startOffset > 0 && lines.Length > 1 ? 1 : 0;
            int end = lines.Length;
            while (end > first && String.IsNullOrEmpty(lines[end - 1]))
                end--;
            int start = Math.Max(first, end - maxLines);
            var sb = new StringBuilder();
            for (int i = start; i < end; i++)
            {
                if (i > start)
                    sb.AppendLine();
                sb.Append(lines[i]);
            }
            return sb.ToString();
        }

        public static DiagnosticReport Diagnose(string gameDirectory, byte[] expectedDllBytes, bool english)
        {
            return Diagnose(gameDirectory, expectedDllBytes, english ? "en" : "tr");
        }

        public static DiagnosticReport Diagnose(string gameDirectory, byte[] expectedDllBytes, string lang)
        {
            lang = SetupLocale.Normalize(lang);
            string root = String.IsNullOrWhiteSpace(gameDirectory) ? "" : Path.GetFullPath(gameDirectory.Trim()).TrimEnd('\\');
            var report = new DiagnosticReport
            {
                GameDirectory = root,
                LogPath = String.IsNullOrEmpty(root) ? "" : Path.Combine(root, "LfsPad.log")
            };
            if (String.IsNullOrEmpty(root) || !Directory.Exists(root))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = Msg(lang, "diag_lbl_folder"),
                    Detail = Msg(lang, "diag_folder_missing")
                });
                return report;
            }
            try
            {
                AssertSafePath(root, true);
            }
            catch (Exception ex)
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = Msg(lang, "diag_lbl_folder"),
                    Detail = ex.Message
                });
                return report;
            }

            // 1. LFS.exe build
            string exePath = Path.Combine(root, "LFS.exe");
            bool foreignDxgi = false;
            if (!File.Exists(exePath))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = "LFS.exe",
                    Detail = Msg(lang, "diag_lfs_missing")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(exePath, false);
                    report.BuildVersion = DetectGameBuild(root);
                    if (report.BuildVersion != null)
                    {
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Ok,
                            Label = "LFS.exe",
                            Detail = Msg(lang, "diag_verified") + report.BuildVersion
                        });
                    }
                    else
                    {
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Warning,
                            Label = "LFS.exe",
                            Detail = Msg(lang, "diag_aob")
                        });
                    }
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Error,
                        Label = "LFS.exe",
                        Detail = ex.Message
                    });
                }
            }

            // 2. installation.json
            string manifestPath = Path.Combine(root, @"addons\LfsPad\installation.json");
            bool manifestValid = false;
            bool manifestPresent = File.Exists(manifestPath);
            if (!manifestPresent)
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Warning,
                    Label = "installation.json",
                    Detail = Msg(lang, "diag_rec_missing")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(manifestPath, false);
                    ReadInstallation(root, manifestPath, false);
                    manifestValid = true;
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Ok,
                        Label = "installation.json",
                        Detail = Msg(lang, "diag_rec_ok")
                    });
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Warning,
                        Label = "installation.json",
                        Detail = Msg(lang, "diag_rec_bad") + ex.Message
                    });
                }
            }

            // 3. dxgi.dll
            string dxgiPath = Path.Combine(root, "dxgi.dll");
            bool dllHealthy = false;
            if (!File.Exists(dxgiPath))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = "dxgi.dll",
                    Detail = Msg(lang, "diag_dxgi_missing")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(dxgiPath, false);
                    AssertWin32Dll(dxgiPath);
                    string expectedHash = (expectedDllBytes != null && expectedDllBytes.Length > 0)
                        ? Sha256HexBytes(expectedDllBytes) : "";
                    string diskHash = Sha256Hex(dxgiPath);
                    if (!IsLikelyLfsPadOrEmpty(dxgiPath, manifestPath, expectedHash))
                    {
                        foreignDxgi = true;
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Error,
                            Label = "dxgi.dll",
                            Detail = Msg(lang, "diag_dxgi_other")
                        });
                    }
                    else if (!String.IsNullOrEmpty(expectedHash))
                    {
                        if (String.Equals(diskHash, expectedHash, StringComparison.OrdinalIgnoreCase))
                        {
                            dllHealthy = true;
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Ok,
                                Label = "dxgi.dll",
                                Detail = Msg(lang, "diag_dxgi_match")
                            });
                        }
                        else
                        {
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Warning,
                                Label = "dxgi.dll",
                                Detail = Msg(lang, "diag_dxgi_old")
                            });
                        }
                    }
                    else
                    {
                        dllHealthy = true;
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Ok,
                            Label = "dxgi.dll",
                            Detail = Msg(lang, "diag_dxgi_valid")
                        });
                    }
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Error,
                        Label = "dxgi.dll",
                        Detail = ex.Message
                    });
                }
            }

            // 4. autoexec.lfs & LfsPad.ini port
            string autoexecPath = Path.Combine(root, @"data\script\autoexec.lfs");
            bool inSimOk = false;
            int? scriptPort = null;
            if (!File.Exists(autoexecPath))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = "autoexec.lfs",
                    Detail = Msg(lang, "diag_autoexec_missing")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(autoexecPath, false);
                    scriptPort = GetStartupInSimPort(ReadGameText(autoexecPath).Text, lang);
                    if (!scriptPort.HasValue)
                    {
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Error,
                            Label = "autoexec.lfs",
                            Detail = Msg(lang, "diag_insim_missing")
                        });
                    }
                    else
                    {
                        int iniPort = File.Exists(Path.Combine(root, "LfsPad.ini"))
                            ? GetLfsPadGeneralInt(root, "InSimPort", 29999) : 29999;
                        if (iniPort != scriptPort.Value)
                        {
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Warning,
                                Label = "autoexec.lfs",
                                Detail = String.Format(CultureInfo.InvariantCulture,
                                    Msg(lang, "diag_insim_mismatch"),
                                    scriptPort.Value, iniPort)
                            });
                        }
                        else
                        {
                            inSimOk = true;
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Ok,
                                Label = "autoexec.lfs",
                                Detail = String.Format(CultureInfo.InvariantCulture, "/insim {0} <-> LfsPad.ini (OK)", scriptPort.Value)
                            });
                        }
                    }
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Error,
                        Label = "autoexec.lfs",
                        Detail = ex.Message
                    });
                }
            }

            // 5. cfg.txt OutSim check (informational)
            string cfgPath = Path.Combine(root, "cfg.txt");
            bool outSimNeedsRepair = false;
            if (File.Exists(cfgPath))
            {
                try
                {
                    AssertSafePath(cfgPath, false);
                    string cfgText = ReadGameText(cfgPath).Text;
                    outSimNeedsRepair = OutSimModeZeroRegex.IsMatch(cfgText);
                    Match modeMatch = Regex.Match(cfgText, @"(?im)^OutSim Mode[ \t]+(\d+)");
                    int outSimMode = 0;
                    if (modeMatch.Success)
                        Int32.TryParse(modeMatch.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out outSimMode);
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = outSimMode > 0 ? DiagnosticStatus.Ok : DiagnosticStatus.Warning,
                        Label = "cfg.txt (OutSim)",
                        Detail = outSimMode > 0
                            ? String.Format(CultureInfo.InvariantCulture, Msg(lang, "diag_outsim_on"), outSimMode)
                            : Msg(lang, "diag_outsim_off")
                    });
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Warning,
                        Label = "cfg.txt (OutSim)",
                        Detail = ex.Message
                    });
                }
            }

            // 6. LfsPad.log tail
            if (File.Exists(report.LogPath))
            {
                try
                {
                    AssertSafePath(report.LogPath, false);
                    var fi = new FileInfo(report.LogPath);
                    report.LogTail = ReadLogTail(report.LogPath, 65536, 8);
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Ok,
                        Label = "LfsPad.log",
                        Detail = String.Format(CultureInfo.InvariantCulture, Msg(lang, "diag_log_ok"), fi.Length)
                    });
                }
                catch
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Warning,
                        Label = "LfsPad.log",
                        Detail = Msg(lang, "diag_log_err")
                    });
                }
            }
            else
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Warning,
                    Label = "LfsPad.log",
                    Detail = Msg(lang, "diag_log_none")
                });
            }

            report.CanRepair = report.BuildVersion != null && !foreignDxgi &&
                (!dllHealthy || !manifestValid || !inSimOk || outSimNeedsRepair || !File.Exists(Path.Combine(root, "LfsPad.ini")));
            return report;
        }
    }
}

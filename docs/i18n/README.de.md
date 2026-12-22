<div align="center">

<img src="../../docs/assets/banner.svg?v=1.1.3" alt="LfsPad - Gamepad-Support für Live for Speed" width="100%" />

[English](../../README.md) | [Türkçe](README.tr.md) | **Deutsch** | [Français](README.fr.md) | [Español](README.es.md) | [Português (BR)](README.pt-BR.md) | [Polski](README.pl.md) | [Русский](README.ru.md)

</div>

# LfsPad

LfsPad erweitert **Live for Speed** (`0.8C38`-`0.8C45` und `0.8D`) um vollständige Gamepad-Unterstützung. Es wird über `dxgi.dll` geladen, fügt unter **Optionen -> Steuerung** den Tab **Gamepad** ein (Anzeige, Update und Sprache unter **Anzeige** und **Sonstige**) und blendet die Menü-Überlagerung automatisch aus, sobald Maus oder Tastatur genutzt werden.

Oberfläche und Installer sind in 8 Sprachen enthalten: **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski und Русский**. Standardmäßig folgt LfsPad der LFS-Sprache (`Language=auto`), lässt sich aber unter **Optionen -> Sonstige** fest einstellen.

## Funktionen

- **Menüs, Garage und Texteingabe:** Steuerung aller Menüs, Replays, Server- und Mod-Listen, Garagen-Tabs, Farben und der 3D-Ansicht per Steuerkreuz oder linkem Stick. `LT`/`RT` blättern schnell und ändern Schieberegler in größeren Schritten (`Links`/`Rechts` regelt Regler direkt). Der rechte Stick aktiviert einen Zeiger, der über Schaltflächen langsamer wird (`R3` rastet ihn ein). `Y` springt bei Mods/Servern zur Suche, `Start` bestätigt Unterbildschirme direkt.
- **Bildschirmtastatur in 8 Layouts:** Passend zur aktiven Sprache (inkl. Deutsch QWERTZ) öffnet sie sich automatisch in Textdialogen, Chat (`T`) und Suchfeldern.
- **Lenkhilfe, Pedale und Vibration:** Geschwindigkeits- und radstandsabhängige Lenkhilfe (*Ausgewogen*, *Stark*, *Drift*, *Aus*), Lenk- und Pedalkurven, getrennte Totzonen, Soft-ABS und 4 Fahrprofile. Vibration über OutSim/InSim plus Xbox Impulse Triggers (WGI) und USB-DualSense-Trigger/LED.
- **38 Fahrkürzel und Ebenen:** Blinker/Licht direkt auf dem Steuerkreuz, Schnellmenü auf kurzem Tipp (`Back`) mit 4 Tabs und 2x-Bestätigung für rennbeendende Befehle. Sekundärebene (`LB`/`RB`/`L3`/`R3`/`Back`) und Langdruck-Ebene stellen 28 virtuelle DirectInput-Tasten bereit.
- **Sauberer Loader & Updates:** Läuft über `dxgi.dll` ohne Konflikte mit `dinput8.dll`-Plugins, nutzt bei unbekannten LFS-Builds einen AoB-Scanner und prüft GitHub-Updates per HTTPS mit SHA-256.

## Installation

1. LFS schließen, `LfsPad-1.1.3-setup.exe` von den [GitHub Releases](https://github.com/bervictus/LfsPad/releases/latest) herunterladen und starten.
2. Oben rechts bei Bedarf die Sprache wählen und den LFS-Ordner (`LFS.exe`) bestätigen.
3. **Installieren** (oder **Aktualisieren**) klicken und LFS starten. `LfsPad.ini` und Tastenbelegungen bleiben erhalten; `OutSim Mode 0` in `cfg.txt` wird automatisch aktiviert.

> [!NOTE]
> **Windows SmartScreen:** Da LfsPad kein kommerzielles Zertifikat nutzt, kann SmartScreen warnen. Über **Weitere Informationen -> Trotzdem ausführen** fortfahren oder vorher den SHA-256-Hash prüfen.

## Dokumentation

Steuerungshandbuch: [DE](CONTROLS.de.md) | [EN](../../CONTROLS.md) | [TR](../../KONTROLLER.md) | [FR](CONTROLS.fr.md) | [ES](CONTROLS.es.md) | [PT-BR](CONTROLS.pt-BR.md) | [PL](CONTROLS.pl.md) | [RU](CONTROLS.ru.md)

Technische Docs: [ARCHITECTURE.md](../../ARCHITECTURE.md) | [CHANGELOG.md](../../CHANGELOG.md) | [SECURITY.md](../../SECURITY.md) | [LICENSE](../../LICENSE)

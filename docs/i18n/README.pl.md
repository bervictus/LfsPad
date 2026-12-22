<div align="center">

<img src="../../docs/assets/banner.svg?v=1.1.2" alt="LfsPad - Obsługa pada dla Live for Speed" width="100%" />

[English](../../README.md) | [Türkçe](README.tr.md) | [Deutsch](README.de.md) | [Français](README.fr.md) | [Español](README.es.md) | [Português (BR)](README.pt-BR.md) | **Polski** | [Русский](README.ru.md)

</div>

# LfsPad

LfsPad dodaje pełną obsługę kontrolera w **Live for Speed** (`0.8C38`-`0.8C45` oraz `0.8D`). Ładuje się jako `dxgi.dll`, dodaje zakładkę **Gamepad** w **Opcje -> Sterowanie** (HUD, aktualizacje i język w **Ekran** oraz **Różne**) i automatycznie ukrywa nakładkę, gdy używasz myszy lub klawiatury.

Interfejs i instalator obsługują 8 języków: **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski i Русский**. Domyślnie LfsPad śledzi język LFS (`Language=auto`), a w **Opcje -> Różne** możesz wybrać stały język.

## Funkcje

- **Menu, garaż i wpisywanie tekstu:** Nawigacja po menu, powtórkach, listach serwerów i modów, garażu, kolorach i widoku 3D krzyżakiem lub lewym drążkiem. `LT`/`RT` przewijają strony i przyspieszają suwaki (`Lewo`/`Prawo` zmienia wartość od razu). Prawy drążek włącza kursor (`R3` blokuje). `Y` skacze do wyszukiwarki modów/serwerów, `Start` zatwierdza podmenu.
- **Klawiatura ekranowa w 8 układach:** Z polskimi znakami (`ąćęłńóśźż`); otwiera się automatycznie w czacie (`T`), oknach tekstowych i wyszukiwarkach.
- **Prowadzenie i wibracje:** Asystent skrętu (*Zbalansowany*, *Mocny*, *Drift*, *Wył.*), krzywe skrętu i pedałów, osobne martwe strefy, Soft-ABS i 4 presety. Wibracje z OutSim/InSim, Xbox Impulse Triggers (WGI) oraz triggery/LED DualSense po USB.
- **38 skrótów i warstwy:** Kierunkowskazy i światła na krzyżaku, szybkie menu z 4 zakładkami po krótkim kliknięciu `Back` i podwójnym potwierdzeniem dla krytycznych komend. Druga warstwa i przytrzymanie dają 28 wirtualnych przycisków DirectInput.
- **Bezpieczny loader i aktualizacje:** Działa przez `dxgi.dll` bez kolizji z pluginami `dinput8.dll`, ma skaner AoB dla nowszych wersji LFS i sprawdza aktualizacje z GitHuba po HTTPS z SHA-256.

## Instalacja

1. Zamknij LFS, pobierz `LfsPad-1.1.2-setup.exe` z [GitHub Releases](https://github.com/bervictus/LfsPad/releases/latest) i uruchom go.
2. W razie potrzeby wybierz język w prawym górnym rogu i wskaż folder z `LFS.exe`.
3. Kliknij **Zainstaluj** (lub **Aktualizuj**) i włącz LFS. Plik `LfsPad.ini` zostaje zachowany, a `OutSim Mode 0` w `cfg.txt` włącza się automatycznie.

> [!NOTE]
> **Windows SmartScreen:** Brak komercyjnego certyfikatu może wywołać ostrzeżenie. Kliknij **Więcej informacji -> Uruchom mimo to** lub sprawdź sumę SHA-256 przed uruchomieniem.

## Dokumentacja

Poradnik sterowania: [PL](CONTROLS.pl.md) | [EN](../../CONTROLS.md) | [TR](../../KONTROLLER.md) | [DE](CONTROLS.de.md) | [FR](CONTROLS.fr.md) | [ES](CONTROLS.es.md) | [PT-BR](CONTROLS.pt-BR.md) | [RU](CONTROLS.ru.md)

Dokumentacja techniczna: [ARCHITECTURE.md](../../ARCHITECTURE.md) | [CHANGELOG.md](../../CHANGELOG.md) | [SECURITY.md](../../SECURITY.md) | [LICENSE](../../LICENSE)

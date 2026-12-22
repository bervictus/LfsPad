<div align="center">

<img src="../../docs/assets/banner.svg?v=1.1.2" alt="LfsPad - Support manette pour Live for Speed" width="100%" />

[English](../../README.md) | [Türkçe](README.tr.md) | [Deutsch](README.de.md) | **Français** | [Español](README.es.md) | [Português (BR)](README.pt-BR.md) | [Polski](README.pl.md) | [Русский](README.ru.md)

</div>

# LfsPad

LfsPad ajoute un support manette complet à **Live for Speed** (`0.8C38`-`0.8C45` et `0.8D`). Il se charge via `dxgi.dll`, ajoute l'onglet **Gamepad** dans **Options -> Contrôles** (options d'affichage, de mise à jour et de langue dans **Affichage** et **Divers**) et masque la surcouche dès que vous touchez la souris ou le clavier.

L'interface et l'installateur sont disponibles en 8 langues : **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski et Русский**. Par défaut LfsPad suit la langue de LFS (`Language=auto`), modifiable dans **Options -> Divers**.

## Fonctionnalités

- **Menus, garage et saisie de texte :** Naviguez dans les menus, ralentis, listes de serveurs/mods, onglets du garage, couleurs et vue 3D à la croix ou au stick gauche. `LT`/`RT` changent de page et règlent les curseurs plus vite (`Gauche`/`Droite` règle directement). Le stick droit active un pointeur qui ralentit sur les boutons (`R3` verrouille). `Y` va à la recherche Mods/Serveurs, `Start` valide directement.
- **Clavier virtuel en 8 dispositions :** Suit la langue active (dont Français AZERTY) et s'ouvre dans les boîtes de texte, le chat (`T`) et les champs de recherche.
- **Conduite et retour haptique :** Aide à la direction (*Équilibré*, *Fort*, *Drift*, *Off*), courbes de direction et pédales, zones mortes séparées, Soft-ABS et 4 préréglages. Vibration via OutSim/InSim, Xbox Impulse Triggers (WGI) et gâchettes/LED DualSense en USB.
- **38 raccourcis et couches :** Clignotants/feux sur la croix, menu rapide à 4 onglets sur un appui court (`Back`) avec double confirmation pour les actions critiques. Couche secondaire et appui long exposant 28 boutons DirectInput virtuels.
- **Chargeur propre et mises à jour :** Chargé via `dxgi.dll` (compatible avec les plugins `dinput8.dll`), scanner AoB pour les versions LFS inconnues et vérifications GitHub HTTPS avec SHA-256.

## Installation

1. Fermez LFS, téléchargez `LfsPad-1.1.2-setup.exe` depuis les [Releases GitHub](https://github.com/bervictus/LfsPad/releases/latest) et lancez-le.
2. Choisissez votre langue en haut à droite si besoin et confirmez le dossier de `LFS.exe`.
3. Cliquez sur **Installer** (ou **Mettre à jour**) puis démarrez LFS. `LfsPad.ini` est conservé et `OutSim Mode 0` est activé automatiquement dans `cfg.txt`.

> [!NOTE]
> **Windows SmartScreen :** Sans certificat commercial, SmartScreen peut afficher un avertissement. Cliquez sur **Informations complémentaires -> Exécuter quand même** ou vérifiez d'abord le SHA-256.

## Documentation

Guide des commandes : [FR](CONTROLS.fr.md) | [EN](../../CONTROLS.md) | [TR](../../KONTROLLER.md) | [DE](CONTROLS.de.md) | [ES](CONTROLS.es.md) | [PT-BR](CONTROLS.pt-BR.md) | [PL](CONTROLS.pl.md) | [RU](CONTROLS.ru.md)

Documentation technique : [ARCHITECTURE.md](../../ARCHITECTURE.md) | [CHANGELOG.md](../../CHANGELOG.md) | [SECURITY.md](../../SECURITY.md) | [LICENSE](../../LICENSE)

<div align="center">

<img src="../../docs/assets/banner.svg?v=1.1.3" alt="LfsPad - Soporte de mando para Live for Speed" width="100%" />

[English](../../README.md) | [Türkçe](README.tr.md) | [Deutsch](README.de.md) | [Français](README.fr.md) | **Español** | [Português (BR)](README.pt-BR.md) | [Polski](README.pl.md) | [Русский](README.ru.md)

</div>

# LfsPad

LfsPad añade soporte completo de mando a **Live for Speed** (`0.8C38`-`0.8C45` y `0.8D`). Se carga mediante `dxgi.dll`, agrega la pestaña **Gamepad** en **Opciones -> Controles** (pantalla, actualizaciones e idioma en **Pantalla** y **Otros**) y oculta la interfaz del mando al usar ratón o teclado.

La interfaz y el instalador incluyen 8 idiomas: **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski y Русский**. Por defecto sigue el idioma de LFS (`Language=auto`) y se puede fijar en **Opciones -> Otros**.

## Funciones

- **Menús, garaje y texto:** Navegación por menús, repeticiones, listas de servidores/mods, garaje, colores y vista 3D con cruceta o stick izquierdo. `LT`/`RT` avanzan página y aceleran deslizadores (`Izquierda`/`Derecha` los ajusta directo). El stick derecho activa un puntero preciso (`R3` lo fija). `Y` salta a Buscar en Mods/Servidores y `Start` confirma subpantallas.
- **Teclado en pantalla en 8 idiomas:** Incluye layout español con `ñ` y acentos; se abre automáticamente en chat (`T`), diálogos y búsquedas.
- **Conducción y vibración:** Asistencia de dirección (*Equilibrado*, *Fuerte*, *Drift*, *Off*), curvas de dirección y pedales, zonas muertas separadas, Soft-ABS y 4 preajustes. Vibración con OutSim/InSim, Xbox Impulse Triggers (WGI) y gatillos/LED DualSense por USB.
- **38 atajos y capas:** Luces e intermitentes en la cruceta, menú rápido de 4 pestañas con toque corto en `Back` y doble confirmación para acciones críticas. Capa secundaria y pulsación larga con 28 botones virtuales de DirectInput.
- **Carga limpia y actualizaciones:** Funciona por `dxgi.dll` sin chocar con plugins `dinput8.dll`, usa escaneo AoB en versiones nuevas y verifica actualizaciones de GitHub por HTTPS + SHA-256.

## Instalación

1. Cierra LFS, descarga `LfsPad-1.1.3-setup.exe` desde [GitHub Releases](https://github.com/bervictus/LfsPad/releases/latest) y ejecútalo.
2. Elige idioma arriba a la derecha si lo necesitas y confirma la carpeta con `LFS.exe`.
3. Pulsa **Instalar** (o **Actualizar**) y abre LFS. Se conserva `LfsPad.ini` y se activa `OutSim Mode 2` en `cfg.txt` si estaba en `0`.

> [!NOTE]
> **Windows SmartScreen:** Al no tener firma comercial, SmartScreen puede avisar la primera vez. Pulsa **Más información -> Ejecutar de todas formas** o comprueba el hash SHA-256.

## Documentación

Guía de controles: [ES](CONTROLS.es.md) | [EN](../../CONTROLS.md) | [TR](../../KONTROLLER.md) | [DE](CONTROLS.de.md) | [FR](CONTROLS.fr.md) | [PT-BR](CONTROLS.pt-BR.md) | [PL](CONTROLS.pl.md) | [RU](CONTROLS.ru.md)

Documentación técnica: [ARCHITECTURE.md](../../ARCHITECTURE.md) | [CHANGELOG.md](../../CHANGELOG.md) | [SECURITY.md](../../SECURITY.md) | [LICENSE](../../LICENSE)

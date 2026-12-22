<div align="center">

<img src="../../docs/assets/banner.svg?v=1.1.2" alt="LfsPad - Suporte a controle para Live for Speed" width="100%" />

[English](../../README.md) | [Türkçe](README.tr.md) | [Deutsch](README.de.md) | [Français](README.fr.md) | [Español](README.es.md) | **Português (BR)** | [Polski](README.pl.md) | [Русский](README.ru.md)

</div>

# LfsPad

O LfsPad adiciona suporte completo a controle no **Live for Speed** (`0.8C38`-`0.8C45` e `0.8D`). Ele carrega como `dxgi.dll`, coloca a aba **Gamepad** em **Opções -> Controles** (HUD, atualizações e idioma em **Tela** e **Diversos**) e esconde a interface do controle sempre que você mexe no mouse ou teclado.

A interface e o instalador têm 8 idiomas: **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski e Русский**. Por padrão ele segue o idioma do LFS (`Language=auto`), e você pode fixar outro em **Opções -> Diversos**.

## Recursos

- **Menus, garagem e texto:** Navegação pelos menus, replays, listas de servidores/mods, garagem, cores e visualizador 3D pelo direcional ou analógico esquerdo. `LT`/`RT` mudam de página e ajustam barras mais rápido (`Esquerda`/`Direita` ajusta direto). O analógico direito abre um cursor preciso (`R3` trava). `Y` pula para a busca em Mods/Servidores e `Start` confirma subtelas.
- **Teclado virtual em 8 layouts:** Inclui acentos e `ç` para português, abrindo sozinho no chat (`T`), caixas de texto e buscas.
- **Direção e vibração:** Assistência de direção (*Equilibrado*, *Forte*, *Drift*, *Off*), curvas de direção e pedais, zonas mortas separadas, Soft-ABS e 4 predefinições. Vibração via OutSim/InSim, Xbox Impulse Triggers (WGI) e gatilhos/LED DualSense por USB.
- **38 atalhos e camadas:** Setas e faróis no direcional, menu rápido de 4 abas com toque curto em `Back` e confirmação dupla para ações críticas. Camada secundária e toque longo criam 28 botões virtuais no DirectInput.
- **Carregamento seguro e updates:** Usa `dxgi.dll` sem conflitar com plugins `dinput8.dll`, tem scanner AoB para versões futuras e verifica atualizações no GitHub via HTTPS e SHA-256.

## Instalação

1. Feche o LFS, baixe `LfsPad-1.1.2-setup.exe` em [GitHub Releases](https://github.com/bervictus/LfsPad/releases/latest) e execute.
2. Escolha o idioma no canto superior direito se precisar e confirme a pasta com `LFS.exe`.
3. Clique em **Instalar** (ou **Atualizar**) e abra o LFS. Seu `LfsPad.ini` é mantido e `OutSim Mode 0` no `cfg.txt` é ativado automaticamente.

> [!NOTE]
> **Windows SmartScreen:** Sem certificado comercial, o SmartScreen pode avisar na primeira execução. Clique em **Mais informações -> Executar assim mesmo** ou confira o SHA-256 antes.

## Documentação

Guia de controles: [PT-BR](CONTROLS.pt-BR.md) | [EN](../../CONTROLS.md) | [TR](../../KONTROLLER.md) | [DE](CONTROLS.de.md) | [FR](CONTROLS.fr.md) | [ES](CONTROLS.es.md) | [PL](CONTROLS.pl.md) | [RU](CONTROLS.ru.md)

Documentação técnica: [ARCHITECTURE.md](../../ARCHITECTURE.md) | [CHANGELOG.md](../../CHANGELOG.md) | [SECURITY.md](../../SECURITY.md) | [LICENSE](../../LICENSE)

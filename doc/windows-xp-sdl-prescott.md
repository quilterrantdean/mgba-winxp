# Build Windows XP 32-bit / Pentium 4 Prescott — SDL-only

O workflow [`.github/workflows/windows-xp-sdl-prescott.yml`](../.github/workflows/windows-xp-sdl-prescott.yml)
compila um pacote portátil **apenas com o frontend SDL** para Windows XP
de 32 bits. É o **único** workflow XP desta branch
(`arena/cd0b18d6-mgba-winxp`): o workflow combinado Qt+SDL da sessão
anterior (`windows-xp-prescott.yml`, branch `arena/f3c77b09-mgba-winxp`)
não foi portado, para não correr uma build Qt desnecessária. O artefacto
fica disponível no separador **Actions** como
`mgba-sdl-windows-xp-i686-prescott`.

## Frontend incluído

- `mgba-sdl.exe` — frontend SDL2 independente. É o único executável do pacote.

Não há frontend Qt neste pacote: sem menus/diálogos Qt, sem DLLs Qt,
sem `plugins/` e sem `qt.conf`. As definições fazem-se editando o
`config.ini` ao lado do executável (ver `res/mgba-sdl-config.ini`) e
reiniciando. Atalhos de teclado upstream: F1–F9 save/load de estados,
Tab fast-forward, Backquote rewind, F11 fullscreen, F12 screenshot.

## Decisões desta branch (acordadas antes de portar)

- **Base limpa:** `master` atual (`134f589`, já atualizado com o upstream),
  com portação seletiva das correções XP/SDL da branch de referência —
  sem merge dessa branch e sem alterações Qt.
- **Sem código novo de vídeo:** mantém-se o comportamento validado —
  imagem esticada à janela, sem lock de proporção nem escala inteira.
  Proporção/escala inteira ficam para uma sessão seguinte, depois de
  teste no hardware real (ver `.agents/windows-xp-sdl-findings.md`).
- **Renderer automático, sem opção no INI:** tenta Direct3D acelerado
  com VSync, depois acelerado sem VSync, depois software.
- **Nome:** executável `mgba-sdl.exe`; artefacto
  `mgba-sdl-windows-xp-i686-prescott`.
- **Um só workflow**, limitado por `push` a esta branch (+ `pull_request`
  e `workflow_dispatch`). Se a branch for fundida para `master`, retirar
  o filtro `branches:` do trigger `push`.

## Alvo e compatibilidade

- MinGW-w64/GCC `i686` com modelo de threads POSIX; executável PE de 32 bits.
  O modelo `win32` do GCC pode emitir imports de APIs introduzidas no Vista,
  incluindo variáveis de condição e `GetThreadId`.
- API Windows limitada a XP (`WINVER`, `_WIN32_WINNT` e `NTDDI_VERSION` em
  `0x0501` / `0x05010000`).
- `-march=prescott -mtune=prescott -mfpmath=sse`; requer SSE3. O alvo é um
  Pentium 4 Prescott, não um Northwood ou CPU sem SSE3.
- SDL 2.0.22 é compilado estaticamente para XP. O core mGBA e o runtime
  MinGW do frontend SDL também são ligados estaticamente
  (`-static -static-libgcc -static-libstdc++` só no exe SDL), por isso o
  pacote não inclui DLLs MinGW nem de SDL — só o sistema operativo as
  fornece. O Winpthreads é recompilado do tag `v10.0.0` com a API XP
  para evitar o import de `GetTickCount64` do runtime pré-compilado.
- A rotina `DwmSetWindowAttribute`, introduzida muito depois de XP, fica
  fora da compilação XP e `dwmapi.dll` não é ligado.

Perfil de features (igual ao validado na sessão anterior, só sem Qt):
`BUILD_GL/GLES2/GLES3/USE_EPOXY=OFF`, `BUILD_LTO=ON`,
`USE_ZLIB/PNG/SQLITE3/LZMA=ON`, `USE_FFMPEG/LUA/JSON_C/FREETYPE/DISCORD_RPC=OFF`,
`ENABLE_SCRIPTING/DEBUGGERS/GDB_STUB=OFF`, testes/headless/libretro OFF.

## Configuração portátil

O pacote inclui `config.ini` (de `res/mgba-sdl-config.ini`) e
`portable.ini` (`[portable] path=.`), para manter dados/configuração na
pasta do pacote. O modelo traz 42 opções em `[ports.sdl]`, bindings de
teclado nomeados em `[gba.input.SDLK]` e de controlador SDL2 em
`[gba.input.SDLC]`. O código SDL lê ainda `videoScale` (1–16, se não vier
da linha de comandos), `sampleRate`, volume/mute e fast-forward ao
segurar Tab, flags de dados extra dos save states, e pause/mute ao
perder o foco/minimizar.

## Vídeo, renderer e VSync

O backend OpenGL/GLES do mGBA está desativado. O SDL 2.0.22 é compilado
com DirectX/renderer D3D e XInput; OpenGL, GLES e Vulkan do SDL estão
desligados, bem como WASAPI, HIDAPI e Windows Gaming Input. O áudio
força DirectSound via hint SDL quando `SDL_AUDIODRIVER` não está
definido no ambiente.

Não há opção no `config.ini` para escolher Direct3D/OpenGL/software:
o frontend usa `SDL_CreateRenderer` com seleção automática e fallbacks
(acelerado+vsync → acelerado → software). `videoSync=0/1` controla a
sincronização interna dos frames do mGBA, **não** o VSync da apresentação.

Em fullscreen a textura ocupa a janela toda, pelo que a imagem pode
esticar à proporção do monitor. Não há lock de proporção nem escala
inteira nesta build (decisão acima).

## Verificação e limitações

A CI confirma o formato `pei-i386` do `mgba-sdl.exe`, verifica que não
importa DLLs de runtime (SDL/Qt/MinGW são estáticos), que não há
executável Qt na build, e rejeita imports conhecidos posteriores ao XP,
incluindo APIs de Vista em diante e `dwmapi.dll`. Também rejeita
dependências não-sistema por embutir no pacote. A verificação é
estática: o runner não arranca Windows XP e não substitui um teste na
máquina real. Windows XP SP3 é recomendado; o teste final deve ser feito
num Prescott com SSE3 (GeForce FX 5200 incluída): arranque, fallback
software, fullscreen, som, teclado/controlador XInput, fast-forward,
foco/minimização, save/load e encerramento sem crash.

O workflow publica um pacote portátil, não um instalador. O instalador
Inno Setup existente continua a exigir Windows 7 (`MinVersion=6.1`) e
não faz parte deste artefacto.

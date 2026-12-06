# Build Windows XP 32-bit / Pentium 4 Prescott — SDL-only

O workflow [`.github/workflows/windows-xp-sdl-prescott.yml`](../.github/workflows/windows-xp-sdl-prescott.yml)
compila um pacote portátil **apenas com o frontend SDL** para Windows XP
de 32 bits. É o **único** workflow XP da linha SDL-only; os pushes são
observados na branch estável de origem (`arena/cd0b18d6-mgba-winxp`) e na
continuação ativa (`arena/80a73a0d-mgba-winxp`). O workflow combinado Qt+SDL
da sessão anterior (`windows-xp-prescott.yml`, branch
`arena/f3c77b09-mgba-winxp`) não foi portado, para não correr uma build Qt
desnecessária. O artefacto fica disponível no separador **Actions** como
`mgba-sdl-windows-xp-i686-prescott`.

Para utilização, atalhos, pastas e diagnóstico: **[guia de utilização SDL](windows-xp-sdl-usage.md)**.
O mesmo guia é incluído como `GUIA.txt` no pacote (UTF-8 com BOM/CRLF para o Notepad XP).

## Frontend incluído

- `mgba-sdl.exe` — frontend SDL2 independente. É o único executável do pacote.

Não há frontend Qt neste pacote: sem menus/diálogos Qt, sem DLLs Qt,
sem `plugins/` e sem `qt.conf`. As definições fazem-se editando o
`config.ini` ao lado do executável (ver `res/mgba-sdl-config.ini`) e
reiniciando. Atalhos de teclado: **Shift+F1–F9 guarda** o estado no slot 1–9;
**F1–F9 carrega** esse slot. **Ctrl+F** alterna fullscreen; F12 tira
screenshot, manter Tab ativa fast-forward e manter F10 ativa rewind
(`rewindKey=F10` no novo INI; sem a opção, o fallback é Backquote).
Soltar Tab/F10 termina a ação; Ctrl+P retoma após pausa ou frame advance.
Ctrl+N ou Backslash avança um frame e pausa. F11 não tem ação nesta build.

## Decisões da portação inicial (commit 6d17883)

- **Base limpa:** `master` atual (`134f589`, já atualizado com o upstream),
  com portação seletiva das correções XP/SDL da branch de referência —
  sem merge dessa branch e sem alterações Qt.
- **Vídeo nessa revisão:** mantém-se o comportamento validado — imagem
  esticada à janela, sem lock de proporção nem escala inteira. A decisão
  foi adiar a alteração para uma sessão seguinte e teste no hardware real;
  esta política foi revista na continuação posterior descrita abaixo.
- **Renderer SDL:** `sdlRenderer=auto` (padrão) usa aceleração sem VSync
  (`sdlVSync=0`); `sdlVSync=1` tenta primeiro com VSync. `direct3d` ou
  `software` podem ser forçados no INI e a seleção forçada falha sem trocar
  para outro backend.
- **Nome:** executável `mgba-sdl.exe`; artefacto
  `mgba-sdl-windows-xp-i686-prescott`.
- **Um só workflow XP**, limitado inicialmente por `push` à branch de origem
  (+ `pull_request` e `workflow_dispatch`). A continuação ativa acrescentou
  também a sua branch ao filtro. Se a linha for fundida para `master`, retirar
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
`portable.ini` (`[portable] path=.`), para manter a configuração na
pasta do pacote. O INI distribuído define caminhos ativos `savegamePath=.\Saves`,
`savestatePath=.\States`, `screenshotPath=.\Screenshots`, `patchPath=.\Patches`
e `cheatsPath=.\Cheats`: os dados ficam **na pasta do emulador**, não na do
ROM. As cinco pastas são incluídas no pacote. Caminhos relativos são
resolvidos a partir da pasta da configuração; é necessária permissão de escrita.
Se estes paths forem removidos/comentados, o comportamento upstream volta
à pasta do ROM. Saves antigos não são movidos automaticamente.
O `.sav` é a memória de bateria do jogo, não um save state.
O modelo inclui bindings de
teclado nomeados em `[gba.input.SDLK]` e de controlador SDL2 em
`[gba.input.SDLC]`. O código SDL lê ainda `videoScale` (1–16, se não vier
da linha de comandos), `sampleRate`, volume/mute e fast-forward ao
segurar Tab, flags de dados extra dos save states, e pause/mute ao
perder o foco/minimizar. O INI distribuído ativa `lockAspectRatio=1` e
`lockIntegerScaling=1` no renderer SDL2.

## Vídeo, renderer e VSync

O backend OpenGL/GLES do mGBA está desativado. O SDL 2.0.22 é compilado
com DirectX/renderer D3D e XInput; OpenGL, GLES e Vulkan do SDL estão
desligados, bem como WASAPI, HIDAPI e Windows Gaming Input. O áudio
força o backend DirectSound via hint SDL quando `SDL_AUDIODRIVER` não está
definido no ambiente, e abre o dispositivo de reprodução padrão do Windows.
Se esse dispositivo padrão for a Audigy, o PCM estéreo chega à placa por
DirectSound. A placa não executa a emulação nem o resampling: o core e o
resampler sinc (16 amostras por canal) continuam a consumir CPU. Com
`logLevel=15`, o log INFO mostra o backend/formato de áudio negociado e o nome
(flags) do renderer escolhido, útil para confirmar se houve fallback para software.
O INI distribuído tem `logLevel=7` e `logToFile=0`: para registar esses INFO num
ficheiro, ativar ambos `logLevel=15` e `logToFile=1` e indicar em `logFile` um
caminho absoluto gravável. Os pontos de emissão são `sw-sdl2.c` (renderer) e
`sdl-audio.c` (backend/formato de áudio).

`[ports.sdl] sdlRenderer=auto` tenta aceleração e depois software.
`sdlVSync=0` (padrão) cria o renderer acelerado sem VSync; `sdlVSync=1` tenta
com VSync e, se o driver recusar, repete sem ele. Com Direct3D forçado, a
seleção não muda de driver; se ambas as tentativas falharem, o arranque falha.
`software` é sempre criado sem VSync de apresentação. O log INFO indica se o
VSync ficou ativo. `videoSync=0/1` controla a espera interna de frames do mGBA,
não o VSync SDL. Durante Tab, o loop SDL2 suspende/restaura o VSync apenas se
ficou ativo na criação (SDL 2.0.18+); falhas do driver são registadas. OpenGL
não está compilado nesta build: SDL e mGBA têm o suporte OpenGL desligado.

O fullscreen continua borderless (`SDL_WINDOW_FULLSCREEN_DESKTOP`) e não
muda a resolução do desktop. O renderer SDL2 consulta as dimensões da textura
e a saída atual, por isso não depende de uma resolução fixa. Sem escala na
linha de comandos, `lockAspectRatio=1` e `lockIntegerScaling=1` escolhem o maior
fator inteiro **uniforme** que cabe, centrado com barras pretas. `-1`…`-8` ou
`--scale X` pedem esse fator também em fullscreen; se não couber, usa-se o maior
que caiba. Se nem 1× couber, o frontend reduz proporcionalmente. O ajuste é
recalculado ao alternar fullscreen ou receber um evento de tamanho.

`videoScale` continua a definir apenas o tamanho inicial da janela. Com
`lockAspectRatio=1` e `lockIntegerScaling=0`, o ajuste de proporção usa escala
fracionária; com ambos em 0, a textura volta a ocupar toda a saída. A CI só
verifica compilação e imports; o utilizador reportou no XP que `auto` escolhe
Direct3D e que `sdlVSync=0` estabiliza em 60 FPS/100% e elimina os pops de áudio.
Com VSync ligado, reportara pops e quedas breves (~58 FPS/97%); software forçado
ficou perto de 10 FPS/25%, com CPU a 100%. É um teste numa máquina, não valida
outros drivers ou todo o checklist abaixo.

`fpsCounter=1` (padrão) mostra FPS medido e velocidade face ao ritmo nativo
(ex.: `59.7 FPS 100%`); usar `fpsCounter=0` para ocultar. **Ctrl+F8** alterna
o indicador durante a sessão; `fpsCounterKey=F8` muda a tecla (nome SDL, Ctrl
continua a ser necessário). Em janela, os valores aparecem na barra de título;
em fullscreen, no canto físico superior esquerdo do ecrã, usando as barras
pretas quando houver espaço e podendo sobrepor ligeiramente a imagem. A leitura
usa os frames emulados (também acompanha fast-forward), atualiza a cada 500 ms
e não acrescenta uma cópia de overlay por frame em modo janela. `fpsTarget`
continua a ser apenas o alvo de sincronização. `muteOnRewind=1` silencia o
áudio enquanto a tecla de rewind estiver premida; por omissão é `0`.

Em fullscreen, o cursor do rato oculta-se após 2 segundos sem atividade
(movimento, clique ou roda) e reaparece ao detetar nova atividade. Em janela,
ao perder foco ou ao sair de fullscreen fica visível. `cursorHideDelay` configura
o atraso em segundos; `0` desativa o auto-hide.

## Verificação e limitações

A CI confirma o formato `pei-i386` do `mgba-sdl.exe`, verifica que não
importa DLLs de runtime (SDL/Qt/MinGW são estáticos), que não há
executável Qt na build, e rejeita imports conhecidos posteriores ao XP,
incluindo APIs de Vista em diante e `dwmapi.dll`. Também rejeita
dependências não-sistema por embutir no pacote. A verificação é
estática: o runner não arranca Windows XP e não substitui um teste na
máquina real. Windows XP SP3 é recomendado. Já há um relato de teste físico
que confirma seleção Direct3D e áudio limpo com `sdlVSync=0`; o checklist abaixo
continua útil para validar os restantes casos na máquina alvo: arranque,
software de fallback, fullscreen, teclado/controlador XInput, fast-forward,
foco/minimização, save/load e encerramento sem crash.

O workflow publica um pacote portátil, não um instalador. O instalador
Inno Setup existente continua a exigir Windows 7 (`MinVersion=6.1`) e
não faz parte deste artefacto.

## Correção após teste no XP: caminhos Windows

Foi reportado `Failed to take screenshot` com F12 e ausência de `.sav`.
Encontrou-se um defeito em `separatePath`: `PATH_SEP` vale `/` também no
Windows, pelo que caminhos com `\` não eram separados corretamente e
podiam deixar a pasta inteira no nome do ficheiro de saída. A correção
aceita ambos os separadores no Windows, preserva raízes `C:/` / `C:\`
e ignora pontos nas pastas ao procurar a extensão. Existem testes de
regressão para caminhos absolutos/relativos, mistos, UNC e pastas com pontos.
Há agora avisos quando a abertura do `.sav` ou do ficheiro de estado falha.
É necessário repetir o teste no XP para confirmar a resolução do caso reportado.

## Retorno do teste físico: caminhos relativos e atalhos

O utilizador confirmou que os cinco paths relativos junto do emulador
funcionam; passaram a ser o perfil distribuído. Isto não comprova por si
só a origem do problema anterior do parser.

A leitura de `_mSDLHandleKeypress` revelou que Num Lock/Caps Lock impediam
a condição de Ctrl+F/P/N/R: agora são ignorados. As chamadas de fullscreen
SDL2 têm verificação do resultado. Comandos de uma só pressão ignoram
repetição automática. Foi acrescentado `rewindKey` para evitar a confusão
Backquote/Backslash em layouts PT; F10 é a escolha do INI distribuído.
A perda de foco/minimização também cancela rewind. O loop SDL2 tenta
retirar/restaurar o VSync de apresentação ao entrar/sair de fast-forward.

`python3 scripts/test-sdl-shortcuts.py` testa o handler real com stubs:
Ctrl com todos os estados Num/Caps, fullscreen com erro, hold/release,
repetição, save/load, screenshot, reset e pausa/frame advance/retomar.
Não executa SDL, a máquina emulada ou o driver: o teste físico continua
necessário. Este teste corre no único workflow existente antes da build.

## Rewind: corrupção com histórico curto / trabalho pendente

Relato no XP: `Illegal opcode`/`Jumped to invalid address` e `The game crashed!`
ao manter rewind perto do início; com histórico mais longo, o limite podia
parar corretamente. O relatório é observação de uso, sem dump/debug.

A investigação local reproduziu corrupção de snapshots sem ROM quando
`mCoreRewindRestore` era chamado com `ready=true` (diff ainda pendente): os
buffers já tinham sido trocados por append, mas os índices/diffs ainda eram
da captura anterior. Append também podia ultrapassar trabalho pendente.
Agora ambos terminam o diff pendente sob o mesmo mutex antes de manipular
os snapshots; o worker não o executa de novo. O índice `current` é inicializado
explicitamente e o restauro propaga o resultado do carregamento do estado.

Outro teste ASan demonstrou leitura fora de limites nos bytes finais de
`diffPatchFast`. Corrigidos os ponteiros de bytes, o reinício do offset dos
extents finais e o tratamento byte-a-byte no apply (incluindo offsets não
alinhados); o caminho bulk XOR de 16 bytes mantém-se.

`python3 scripts/test-rewind.py` compila as fontes reais de rewind, PatchFast
e VFS de memória com ASan/UBSan. Só substitui serialização por snapshots
sintéticos. Cobre 0..1055 bytes com quatro padrões e XOR nos dois sentidos,
histórico vazio/curto/cheio/circular, worker pendente controlado, worker
POSIX real, retoma, snapshots de tamanho variável, restauro em lote e falha do load. Corre no workflow único.
Não confirma por si só a causa exata no ROM reportado nem testa Windows XP;
a validação física com a build corrigida continua necessária.

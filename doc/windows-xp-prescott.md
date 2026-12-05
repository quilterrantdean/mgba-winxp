# Build Windows XP 32-bit / Pentium 4 Prescott

O workflow [`.github/workflows/windows-xp-prescott.yml`](../.github/workflows/windows-xp-prescott.yml)
compila um pacote portátil para Windows XP de 32 bits. Corre em pushes, pull
requests e manualmente (`workflow_dispatch`); o artefacto fica disponível no
separador **Actions** como `mgba-windows-xp-i686-prescott`.

## Frontends incluídos

- `mgba.exe` — frontend Qt 5.6.3, com menus, definições e diálogos.
- `mgba-sdl.exe` — frontend SDL2 independente.

No perfil XP, por predefinição, o frontend Qt usa a entrada por teclado do
próprio Qt e não inicializa o driver SDL de gamepads/sensores. O SDL pode
reentrar no loop de mensagens do Qt ao abrir menus; para usar um gamepad, inicia
`mgba-sdl.exe`, que mantém o suporte SDL completo. É possível reativar o driver
no frontend Qt com `-DMGBA_WINDOWS_XP_QT_SDL_INPUT=ON`, mas essa combinação não
está validada no XP e pode reproduzir o crash.

O pacote inclui as DLLs Qt 5.6.3, o plugin Windows em `plugins/platforms`, os
plugins Qt distribuídos pela build, `qt.conf` e as DLLs MinGW necessárias. Os
binários partilham o mesmo core mGBA e SDL2; os papéis dos executáveis não são
intercambiáveis. O Qt é ligado dinamicamente para que as bibliotecas LGPL e os
plugins possam ser substituídos, e os avisos de licença e a referência ao código
fonte estão em `licenses/` e no `README.txt` do pacote.

Qt 5.6.3 foi escolhido por ser a última linha Qt 5 compatível com Windows XP.
É uma versão antiga e já sem manutenção. OpenGL e o backend OpenSSL do Qt estão
desativados para este alvo legado; ambos os frontends usam SDL para áudio. Como
o backend OpenSSL está ausente, a atualização Qt que usa HTTPS não funciona
neste pacote. FFmpeg, Lua scripting, Discord RPC e debugger também ficam
omitidos. O SDL tenta primeiro o renderer Direct3D e recorre ao renderer por
software, sem exigir uma GPU OpenGL.

Como teste de diagnóstico do crash de menus/encerramento, a build XP do Qt
também desativa a feature opcional `TABLETEVENT`, que faz o plugin Windows do Qt
carregar `Wintab32.dll`. Os dumps confirmam que essa DLL estava carregada, mas
isto ainda não confirma que seja a causa do crash. A alteração retira eventos
específicos de tablet (por exemplo, pressão e inclinação); não altera o core do
emulador, e o suporte Qt pode ser reativado ao compilar com
`MGBA_WINDOWS_XP_QT_TABLET_EVENTS=ON`.

## Alvo e compatibilidade

- MinGW-w64/GCC `i686` com modelo de threads POSIX; executáveis PE de 32 bits.
  O modelo `win32` do GCC pode emitir imports de APIs introduzidas no Vista,
  incluindo variáveis de condição e `GetThreadId`.
- API Windows limitada a XP (`WINVER`, `_WIN32_WINNT` e `NTDDI_VERSION` em
  `0x0501` / `0x05010000`).
- `-march=prescott -mtune=prescott -mfpmath=sse`; requer SSE3. O alvo é um
  Pentium 4 Prescott, não um Northwood ou CPU sem SSE3.
- SDL 2.0.22 é compilado estaticamente para XP. O core mGBA e os runtimes MinGW
  do frontend SDL também são ligados estaticamente. O frontend Qt usa as DLLs
  Qt e os runtimes MinGW dinâmicos listados no pacote, partilhando o mesmo
  runtime C++ das bibliotecas Qt. Continuam a ser utilizadas DLLs do Windows.
- A rotina `DwmSetWindowAttribute`, introduzida muito depois de XP, fica fora
  da compilação XP e `dwmapi.dll` não é ligado.

O workflow compila Qt 5.6.3 a partir do tag upstream `v5.6.3` usando
[`scripts/build-qt5-windows-xp.sh`](../scripts/build-qt5-windows-xp.sh), com um
mkspec que fixa a API XP, o runtime POSIX de Winpthreads e as instruções
Prescott. O Winpthreads é recompilado do tag `v10.0.0` com a API XP para evitar
o import de `GetTickCount64` do runtime pré-compilado. O cache de Actions guarda
a instalação cruzada para evitar recompilar Qt em cada execução.

## Verificação e limitações

A CI confirma o formato `pei-i386` do executável SDL, do Qt e dos DLLs/plugins
Qt; verifica que as dependências DLL não pertencentes ao Windows estão no
pacote; e rejeita imports conhecidos posteriores ao XP, incluindo APIs de Vista
em diante e `dwmapi.dll`. A verificação é estática: o runner não arranca
Windows XP e não substitui um teste na máquina real. Windows XP SP3 é
recomendado; o teste final deve ser feito num Prescott com SSE3.

O workflow publica um pacote portátil, não um instalador. O instalador Inno
Setup existente continua a exigir Windows 7 (`MinVersion=6.1`) e não faz parte
deste artefacto.

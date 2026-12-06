# Utilização — mGBA SDL para Windows XP (pacote Prescott)

Este guia descreve **o código desta branch SDL2**, não a interface Qt.
As correções de atalhos/renderer são compiladas pela CI, mas só o teste
na máquina XP confirma o comportamento do driver e do teclado.

## 1. Instalar, atualizar e abrir um jogo

1. Extrair o pacote para uma pasta onde possas escrever.
2. Manter `portable.ini` e `config.ini` junto de `mgba-sdl.exe`.
3. Abrir um ROM por linha de comandos, entre aspas se houver espaços:

   ```bat
   mgba-sdl.exe "D:\Jogos\jogo.gba"
   ```

   Também podes arrastar o ROM para `mgba-sdl.exe`. Não há menu Qt nem
   seletor de ROM neste frontend. `mgba-sdl.exe --help` lista as opções
   realmente disponíveis; opções da linha de comandos podem sobrepor o INI.
4. Fechar pela cruz da janela (ou Alt+F4 no Windows). Não terminar o processo
   à força, para permitir o encerramento normal e a libertação dos ficheiros.

Ao atualizar, guardar uma cópia de `config.ini` e das pastas de dados.
Substituir só o executável conserva a configuração, **mas não acrescenta
as novas opções**: num INI antigo acrescentar `rewindKey=F10` e os cinco
paths abaixo, dentro de `[ports.sdl]`. Alterações ao INI exigem reiniciar.

## 2. Pastas: tudo junto do emulador

O modelo distribuído agora tem estas opções ativas em `[ports.sdl]`:

```ini
savegamePath=.\Saves
savestatePath=.\States
screenshotPath=.\Screenshots
patchPath=.\Patches
cheatsPath=.\Cheats
```

Com `portable.ini` a conter `[portable]` / `path=.`, estes caminhos relativos
resolvem-se a partir da pasta do emulador/configuração, **não da pasta do
ROM nem da pasta atual da consola**. O core tenta criar cada pasta de um
nível se ela não existir. Se falhar, não há garantia de que o destino seja
usado: verificar permissões e criar a pasta manualmente.

O pacote já inclui as cinco pastas. Remover/comentar os paths repõe o
comportamento upstream de usar a pasta do ROM; não é o perfil recomendado
para este pacote. `portable.ini` sozinho só fixa a pasta da configuração.

| Pasta | Conteúdo |
|---|---|
| `Saves` | `jogo.sav`, memória de bateria usada pelo save interno do jogo |
| `States` | `jogo.ss1` a `jogo.ss9`, estados completos do emulador |
| `Screenshots` | PNG numerados, com o nome-base do ROM |
| `Patches` | Patches automáticos com o mesmo nome-base (`.bps`, `.ups`, `.ips`) |
| `Cheats` | Ficheiros `.cheats`, sujeitos a `cheatAutoload`/`cheatAutosave` |

**Não há migração automática.** Com o emulador fechado, copiar saves antigos
para `Saves`, mantendo o nome-base do ROM. Não sobrescrever um save válido
por um ficheiro vazio. Fazer backup antes. ROMs diferentes com o mesmo
nome-base partilham o mesmo destino: usar nomes distintos para os distinguir.

## 3. Teclado do jogo

Estes são os bindings do modelo; podem ser alterados em `[gba.input.SDLK]`:

| Tecla | Botão emulado |
|---|---|
| X / Z | A / B |
| A / S | L / R |
| Enter / Backspace | Start / Select |
| Setas | Direcional |

Os nomes são lidos por `SDL_GetKeyFromName`, não por posição física da
tecla. O layout do Windows influencia teclas de pontuação. Não associar
Tab, F10/F12 ou F1–F9 a botões do jogo se pretender usar os atalhos:
o binding de jogo sem modificadores tem prioridade sobre o atalho.
Os bindings do comando SDL2 estão em `[gba.input.SDLC]`; os nomes e eixos
presentes no modelo são para controladores reconhecidos pelo SDL.

## 4. Todos os atalhos desta build Windows SDL2

A janela do jogo tem de ter o foco. Ctrl pode ser esquerdo ou direito.
Num Lock e Caps Lock são ignorados na deteção dos atalhos desde a correção
atual. Alt/Shift extra não fazem parte de Ctrl+F/P/N/R/F8.

| Ação | Tecla | Premir/manter/soltar e efeito |
|---|---|---|
| Guardar estado | **Shift+F1…F9** | Premir uma vez; substitui o slot correspondente |
| Carregar estado | **F1…F9** | Premir uma vez; tem de existir estado nesse slot |
| Fullscreen | **Ctrl+F** | Premir uma vez alterna janela/ecrã inteiro; repetir para voltar |
| Pausa / retomar | **Ctrl+P** | Premir uma vez alterna os dois estados |
| Mostrar/ocultar FPS | **Ctrl+F8** (`fpsCounterKey=F8`) | Alterna durante a sessão; mudar `fpsCounterKey` para reatribuir |
| Avançar um frame | **Ctrl+N** ou **Backslash (`\`)** | Executa um frame e **fica pausado**; Ctrl+P retoma execução contínua |
| Fast-forward | **Tab** | **Manter**; **soltar** repõe velocidade/sincronização normais; não é toggle |
| Rewind | **F10 no INI novo** | **Manter** para recuar pelo histórico; **soltar** termina rewind |
| Screenshot | **F12** | Premir uma vez; escreve um PNG em `Screenshots` |
| Reset | **Ctrl+R** | Reinicia a máquina emulada; não é pausa nem regresso de velocidade |
| F11 | — | Sem ação: o debugger não está incluído |

A repetição automática de uma tecla mantida não repete os comandos de uma
só pressão. Para vários frames com Ctrl+N, largar e premir de novo.

Em fullscreen, o ponteiro do rato oculta-se após **2 segundos** sem atividade
do rato e reaparece ao mover, clicar ou usar a roda. Em janela, permanece
visível; também volta a aparecer ao sair de fullscreen ou perder foco. Ajusta
`cursorHideDelay` em segundos no INI; `0` desativa o auto-hide.

### Teclado português: rewind não é frame advance

No código original, rewind é `SDLK_BACKQUOTE` (nome SDL **Backquote**, acento
grave), enquanto `SDLK_BACKSLASH` (barra invertida) faz frame advance.
**São teclas distintas; não escolher uma pela posição indicada num teclado
americano.** A barra invertida avançar um frame e deixar o jogo parado é
o comportamento de frame advance, não rewind.

Para eliminar a ambiguidade, o INI distribuído agora define:

```ini
rewindKey=F10
```

Só há uma tecla de rewind configurada. Se esta opção estiver ausente,
o fallback continua a ser Backquote; se o nome for inválido aparece um aviso
e usa-se Backquote. Pode usar-se outro nome SDL, desde que não colida com
os botões de jogo ou com os restantes atalhos. Depois de editar, reiniciar.

### Como voltar ao jogo normal

- Depois de Tab: soltar Tab.
- Depois de rewind: soltar F10 (ou a tecla configurada).
- Depois de `\`/Ctrl+N: **Ctrl+P** uma vez para sair da pausa.
- Se já estavas pausado antes do rewind/fast-forward, soltar a tecla não
  remove uma pausa manual: usar Ctrl+P.
- Ao perder foco/minimizar, esta revisão cancela fast-forward e rewind,
  para uma tecla largada fora da janela não ficar presa. Não cancela uma
  pausa manual. Se configuraste `pauseOnFocusLost`/`pauseOnMinimize`, a
  pausa criada pela janela é tratada separadamente.

## 5. Velocidade, rewind e limites do Prescott

| Opção em `[ports.sdl]` | Significado efetivo |
|---|---|
| `fpsTarget=60.0` | Alvo de sincronização do core/áudio; não é a medição exibida |
| `fpsCounter=1` | Mostra FPS medido e velocidade nativa (ex.: `59.7 FPS 100%`); usar `0` para ocultar. Em janela usa a barra de título, sem cópia de overlay; em fullscreen, o canto do ecrã. Atualiza aproximadamente duas vezes por segundo |
| `fpsCounterKey=F8` | Ctrl+F8 alterna o OSD durante a sessão; mudar o nome SDL da tecla para reatribuir. F8 sem Ctrl continua a ser o atalho de estado |
| `cursorHideDelay=2` | Em fullscreen, oculta o cursor após este número de segundos sem atividade; movimento/clique/roda mostram-no. `0` desativa |
| `sdlRenderer=auto` | `auto` usa acelerado+VSync → acelerado → software; `direct3d` força Direct3D; `software` força software. Renderer forçado indisponível gera erro, sem fallback |
| `sdlVSync=1` | Pede VSync de apresentação SDL nos renderers acelerados; `0` inicia sem VSync. Independente de `videoSync`; fallback software não usa VSync |
| `audioSync=1` | Espera do core sincronizada com áudio durante execução normal |
| `videoSync=0` | Espera interna do core baseada no ritmo dos frames desligada; **não controla o VSync SDL** |
| `fastForwardHeldRatio=-1` | Tab retira a espera de áudio e de vídeo do core; sem limite de velocidade intencional |
| `fastForwardHeldRatio=2` | Tab pede 2 vezes o alvo, com sincronização de áudio; não garante que o hardware atinja 2x |
| `fastForwardVolume=-1` | Mantém volume normal durante Tab; valor >= 0 substitui-o temporariamente |
| `fastForwardMute=0` | Não silencia especialmente durante Tab; 1 silencia |
| `muteOnRewind=0` | Não silencia durante rewind; usar `1` para silenciar enquanto F10 (ou a tecla configurada) estiver premida |
| `rewindEnable=1` | Permite gravar/restaurar histórico em RAM |
| `rewindBufferCapacity=600` | Até 600 entradas no histórico; não são segundos nem ficheiros de estado |
| `rewindBufferInterval=1` | Acrescenta uma entrada por frame; com alvo 60, 600 entradas são cerca de 10 segundos de histórico |
| `frameskip=0` | Sem salto de frames configurado; aumentar pode reduzir trabalho de desenho mas altera fluidez |

A aceleração depende do trabalho que CPU/renderer conseguem fazer. Tab não
faz o Prescott tornar-se mais rápido se já estiver no limite. Rewind tem
custo de CPU/memória, particularmente relevante nesta máquina.

`[ports.sdl] sdlRenderer=auto` tenta aceleração com VSync, aceleração sem VSync
e depois software. `sdlVSync=1` (padrão) mantém essa tentativa; `sdlVSync=0`
pula diretamente para aceleração sem VSync. Em `direct3d`, a preferência forçada
faz a mesma tentativa com/sem VSync, mas não muda de driver; se falhar, o arranque
falha em vez de cair para software. `software` força o renderer SDL software e
não usa VSync de apresentação. `sdlVSync` é independente de `videoSync`, que
controla a espera interna do core. `auto`, `direct3d` e `software` têm de ser
minúsculos; valor desconhecido em `sdlRenderer` avisa e usa `auto`. OpenGL não
está compilado nesta build XP.

Ao entrar/sair de Tab, o backend SDL2 tenta desativar/restaurar o VSync de
apresentação **se foi originalmente ativado**. É independente de `videoSync`.
Falha do driver gera `Could not change presentation VSync`; nesse caso o VSync
pode continuar a limitar a apresentação. Isto precisa de confirmação com o
driver da FX 5200, não apenas compilação.

### Esgotar o histórico de rewind

É normal chegar à entrada mais antiga e a emulação ficar à espera enquanto
manténs rewind. **Soltar F10 deve permitir continuar** (salvo pausa manual
anterior). Não é normal aparecer `The game crashed!`, `Illegal opcode` ou
`Jumped to invalid address` nessa operação.

Foi reportado esse crash sobretudo fazendo rewind pouco depois de iniciar.
Após a correção, o utilizador confirmou que o rewind funciona no seu equipamento.
Os testes locais encontraram corrupção quando o cálculo de uma diferença
ainda estava pendente no worker; o append/restauro agora termina esse trabalho
sob o mutex antes de mexer nos dois snapshots. Corrigiram-se também acessos
incorretos aos bytes finais do patch de rewind. São defeitos demonstrados
em testes sintéticos, **não uma confirmação de execução do jogo no XP**.

Para validar no equipamento, fazer backup do `.sav` e dos estados, idealmente
testar numa cópia separada da pasta do emulador. Repetir: (1) iniciar e manter
F10 após cerca de um segundo; (2) esgotar o histórico, manter premido e soltar;
(3) deixar correr mais que a capacidade, esgotar e soltar; (4) repetir ciclos
de avançar/recuar. A expectativa é parar no limite e retomar sem instruções
inválidas nem crash. Guardar o log se persistir. Para evitar o defeito nas
builds antigas enquanto se testa a nova, não usar rewind (`rewindEnable=0`
e reiniciar); não é necessário alterar os saves para o desativar.

Para diagnosticar velocidade sem misturar causas: na mesma cena, alternar o
OSD com **Ctrl+F8** e comparar (se não mudar, o desenho do contador não é a
causa principal); depois testar `rewindEnable=0` e reiniciar, pois o padrão
grava histórico em cada frame. Só então comparar execução normal com Tab
mantido. Não avaliar fast-forward estando pausado por frame advance. O áudio
usa resampling sinc em CPU; a Audigy recebe o PCM via DirectSound, mas não
executa a emulação. Para ver o renderer escolhido (e detetar fallback software)
e o backend/formato de áudio negociado, usar `logLevel=15` e consultar as
mensagens INFO. Alterar uma opção de cada vez e guardar uma cópia do INI.

## 6. Saves, estados, screenshots: diferenças e mensagens

- `.sav`: memória persistente do cartucho. Usar o menu Save do próprio jogo
  e dar tempo à sincronização. Não é criado pelo atalho Shift+F1. A abertura
  automática do ficheiro usa `O_CREAT`; se falhar aparece `Could not open
  battery save`. Se houver um `.sav` mas o progresso não persistir, recolher
  as mensagens e confirmar jogo/tipo de memória, em vez de apagar o save.
- Estado: fotografia do estado emulado, guardada/carregada com F1–F9.
  Falha em abrir o ficheiro agora gera aviso; mensagens de sucesso são INFO.
- `saveStateExtdata=11`: inclui screenshot (1), savedata (2) e RTC (8).
  `loadStateExtdata=9`: carrega screenshot (1) e RTC (8), não a savedata (2).
  Não confundir guardar savedata dentro do estado com restaurá-la no `.sav`.
- Screenshot: só a imagem em PNG, não um save. Falha não prova, por si só,
  problema de teclado: `Failed to take screenshot` confirma que F12 chegou
  ao código e que a operação posterior falhou.
- O INI distribuído começa com `logLevel=7` e `logToFile=0`. `logToFile=1`
  só escolhe o destino; não ativa os níveis INFO. Para obter um ficheiro com
  as mensagens de diagnóstico, definir em conjunto:

  ```ini
  logLevel=15
  logToFile=1
  logFile=C:\mGBA\mgba.log
  ```

  A pasta indicada tem de existir e permitir escrita; usar caminho absoluto,
  pois um caminho relativo é resolvido a partir da pasta de trabalho do processo.
  `logLevel=15` inclui FATAL/ERROR/WARN/INFO. O renderer e o áudio são registados
  em `src/platform/sdl/sw-sdl2.c` (`Using SDL video renderer …`) e
  `src/platform/sdl/sdl-audio.c` (`Opened SDL audio with …`). Se o ficheiro não
  puder ser aberto (ou `logFile` não estiver definido), a consola avisa.
  Com `logToStdout=1`, as mensagens do próprio emulador também saem na consola.

## 7. Fullscreen e problemas persistentes

Ctrl+F usa `SDL_SetWindowFullscreen` em modo desktop: não é uma mudança
exclusiva de resolução. O renderer SDL2 usa as dimensões nativas do frame como
logical size e adapta o desenho à saída atual da janela/monitor. O comportamento
distribuído é `lockAspectRatio=1` e `lockIntegerScaling=1`: sem escala na linha
de comandos, escolhe o maior fator inteiro uniforme que cabe, centra a imagem e
deixa barras pretas quando necessário. Se nem 1× couber, reduz proporcionalmente
para mostrar o frame completo. O cálculo atualiza ao alternar fullscreen ou ao
receber uma alteração de tamanho; não depende de uma resolução fixa.

Com `-1`…`-8` ou `--scale X`, o fator inteiro pedido também se aplica ao
fullscreen: por exemplo, `-1 -f` mantém a imagem a 1×. Se o fator pedido não
couber, usa-se o maior fator que cabe; se nem 1× couber, faz-se downscale
proporcional. Sem `-f`, estes argumentos definem o tamanho inicial da janela.
`videoScale` no INI continua a controlar apenas a janela, não o fator fullscreen.

`lockAspectRatio=1` com `lockIntegerScaling=0` mantém a proporção com escala
fracionária. `lockIntegerScaling=1` implica proporção. Para voltar ao stretch,
definir ambos como 0. `fullscreen=1` permite iniciar já em fullscreen;
`fullscreen=0` inicia em janela.

Antes da correção, Num Lock/Caps Lock faziam Ctrl+F e Ctrl+P/N/R ser ignorados.
Na build antiga, desligar ambos é um teste/contorno imediato. Na nova, se a
chamada SDL falhar, a consola mostra `Fullscreen failed: ...`; o estado interno
só muda quando SDL indica sucesso. Sem acesso ao driver não é possível
prometer que só a correção do modificador resolve todos os casos.

Se ainda falhar, recolher:

1. Versão/build usada, comando completo e caminho do ROM (podes ocultar o utilizador).
2. `config.ini` efetivamente carregado, em especial paths, rewind e sincronização.
3. Estado de Num Lock/Caps Lock e se o problema ocorre também com Ctrl esquerdo.
4. Mensagens da consola com `logLevel=15`.
5. Qual ação foi testada (premir/manter/soltar) e se o jogo estava pausado.

### Aviso do slot 4 ao fechar

Uma revisão anterior aceitava Alt+F4 como se fosse F4 simples e tentava
carregar `jogo.ss4` antes do fecho do Windows. Na revisão corrigida, os
atalhos de estados só aceitam nenhuma tecla modificadora (load) ou Shift
(save), ignorando Num/Caps Lock. Ctrl/Alt/GUI não ativam save/load.
Os eventos de teclado ainda em fila depois de o core entrar em fecho são
ignorados. O aviso de ficheiro de estado inexistente mantém-se para pedidos
reais de load: não é suprimido globalmente.

Foi também reportado com fecho pela cruz. O caminho `SDL_QUIT` só termina
o core, não carrega o slot 4; a origem exata nesse caso não foi confirmada
sem observar os eventos na máquina. A proteção contra teclas em fila cobre
eventos posteriores ao pedido de fecho. Se persistir ao usar só a cruz numa
sessão nova sem premir F4/Alt+F4, recolher novamente a mensagem e a build.
Este aviso refere-se a `.ss4`, não é por si só um erro de gravação do `.sav`.

## 8. Restantes opções do modelo INI

Editar dentro de `[ports.sdl]`; booleanos usam 0/1. Esta tabela completa as
opções de velocidade, pastas e extdata já descritas acima. Não acrescentar
opções Qt esperando que criem menus ou atalhos neste frontend.

| Opção (valor do modelo) | Leitura/efeito nesta build |
|---|---|
| `useBios=1` | Tenta usar uma BIOS configurada/compatível; não inclui ficheiros BIOS no pacote |
| `skipBios=0` | Não pede salto da sequência BIOS; depende da BIOS/máquina efetivamente usada |
| `bios`, `gba.bios`, `gb.bios`, `gbc.bios`, `sgb.bios` (comentados) | Caminhos opcionais de BIOS; preferir absolutos para evitar ambiguidade |
| `sgb.borders=1` | Bordas Super Game Boy quando aplicáveis; não é controlo de proporção do renderer SDL |
| `fullscreen=0` | Estado inicial da janela; Ctrl+F altera só a sessão |
| `sdlRenderer=auto` | `auto`, `direct3d` ou `software`; a seleção forçada não tenta outro renderer se falhar |
| `sdlVSync=1` | Pede VSync SDL nos renderers acelerados; `0` desativa-o sem alterar `videoSync` |
| `cursorHideDelay=2` | Segundos sem atividade do rato até ocultar o cursor em fullscreen; `0` desativa; movimento/clique/roda reexibem-no |
| `videoScale=1` | Multiplicador inicial 1–16, se não sobreposto pelo multiplicador da linha de comandos; não define escala fullscreen |
| `lockAspectRatio=1` | Preserva a proporção nativa do frame; ajusta e centra a imagem com barras pretas se necessário |
| `lockIntegerScaling=1` | Usa um único fator inteiro em X/Y quando cabe; implica proporção e reduz proporcionalmente se nem 1× couber |
| `width`, `height` (comentados) | Dimensões de configuração; com videoScale ativo o código recalcula-as a partir da resolução base |
| `sampleRate=44100` | Frequência de áudio pedida ao SDL; SDL pode negociar outra frequência |
| `audioBuffers=1024` | Amostras pedidas por buffer de áudio; há negociação SDL e buffering adicional, não é uma latência exata |
| `volume=256` | Volume normal do core (256 corresponde ao ganho nominal usado pelo frontend) |
| `mute=0` | Silêncio global; também prevalece durante fast-forward |
| `suspendScreensaver=0` | Não pede suspensão do screensaver; 1 permite ao frontend pedi-la |
| `pauseOnFocusLost=0` / `pauseOnMinimize=0` | Pausa automática ao perder foco/minimizar; retoma a pausa de janela quando deixa de se aplicar, sem remover uma pausa manual anterior |
| `muteOnFocusLost=0` / `muteOnMinimize=0` | Mute automático de janela, separado do mute global |
| `cheatAutoload=1` | Tenta carregar `.cheats` com o nome-base do jogo |
| `cheatAutosave=1` | Ativa autosave do dispositivo de cheats; não fornece editor de cheats SDL |
| `logLevel=7` | Máscara: 1 fatal + 2 erro + 4 aviso; `15` acrescenta INFO (inclui renderer/áudio) |
| `logToStdout=1` / `logToFile=0` / `logFile=mgba.log` | Destinos do logger; para ficheiro com INFO, ativar `logToFile=1` **e** `logLevel=15`; `logFile` deve apontar a uma pasta gravável |
| `allowOpposingDirections=0` | Não permite simultaneamente direções opostas no input emulado |
| `gba.forceGbp=0` | Não força deteção do Game Boy Player em jogos GBA |
| `vbaBugCompat=1` | Mantém o modo de compatibilidade de bugs VBA do core; não é um modo de velocidade |
| `idleOptimization=detect` | Deteção/otimização de loops idle do core GBA; o código aceita também `ignore`/`remove`, não os alterar como tentativa aleatória de corrigir atalhos |
| `gb.colors=1` | **Pesquisa de paletas**, não escolha de hardware: 0 nenhuma, 1 CGB, 2 SGB, 3 SGB com fallback CGB |
| `gb.model=DMG` | Modelo preferido para ROMs GB segundo a deteção de compatibilidade do core |
| `sgb.model=SGB` | Modelo preferido para ROMs com suporte SGB |
| `cgb.model=CGB` | Modelo preferido para ROMs CGB |
| `cgb.hybridModel=CGB` | Modelo preferido para ROMs híbridos GB/CGB |
| `cgb.sgbModel=CGB` | Modelo preferido para ROMs com suporte CGB/SGB/GB |
| `gb.pal[0]`…`gb.pal[11]` (comentados) | Entradas de paleta RGB opcionais; não são cores do renderer Windows |

As preferências de modelo GB podem ser afetadas por overrides de cartucho.
Filtragem/blending OpenGL e shaders não fazem parte deste perfil SDL sem
OpenGL; proporção e escala inteira são aplicadas pelo renderer SDL2 através
das opções descritas acima. Os bindings de comando e teclado são secções
separadas, não opções de `[ports.sdl]`.

## 9. Origem da informação (código, não atalhos Qt)

- `src/platform/sdl/sdl-events.c`: `_mSDLHandleKeypress`, cursor auto-hide,
  `_pauseAfterFrame`, `_mSDLSetFastForward`, `_mSDLUpdateWindowBehavior`, bindings e foco.
- `src/platform/sdl/main.c`: leitura de `rewindKey`/opções, carregamento do ROM e `.sav`.
- `src/platform/sdl/sw-sdl2.c`: renderer, cursor timeout, loop de apresentação e VSync durante Tab.
- `src/core/config.c`: diretório portátil e mapeamento das opções.
- `src/core/directories.c`: resolução de paths, criação das pastas e destinos.
- `src/core/core.c`: `.sav`, nomes dos estados e screenshots.
- `src/core/thread.c` (`_frameStarted`, `mCoreThreadSetRewinding`) e
  `src/core/rewind.c`: captura/restauro do histórico, incluindo histórico vazio.
- `src/platform/sdl/sdl-audio.c`: relação entre áudio e `fpsTarget`.
- `include/mgba/core/serialize.h`: bits de extdata.
- `src/gba/core.c`, `src/gb/core.c`, `include/mgba/gb/interface.h`: opções específicas GBA/GB e pesquisa de paletas.
- `scripts/test-rewind.py` / `scripts/tests/rewind-regression.c`: código real de
  rewind, patch e VFS com serialização sintética, ASan/UBSan, trabalho pendente
  e worker POSIX real. Não executa o ROM nem a thread/driver do Windows.
- `scripts/test-sdl-shortcuts.py`: teste do despacho real dos atalhos SDL2 com
  stubs (não testa driver, janela, áudio ou execução no XP).
- `scripts/test-sdl-cursor.py`: exercita os helpers de timeout com relógio SDL
  determinístico e verifica o despacho de eventos do rato; não testa a janela,
  o driver gráfico ou Windows XP real.
- `scripts/test-sdl-renderer.py`: exercita a política `auto` e as tentativas
  explícitas Direct3D/software com stubs; não testa drivers gráficos reais.

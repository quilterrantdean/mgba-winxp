# Achados: mGBA SDL portátil para Windows XP

Documento de passagem para continuar o trabalho numa branch dedicada ao SDL. Regista o que foi verificado nesta sessão e o que ainda precisa de teste no computador real.

## Objetivo de hardware

- Windows XP SP3, 32 bits.
- Pentium 4 HT Prescott, com SSE3.
- GeForce FX 5200 AGP, 128 MB, barramento de 64 bits.
- Objetivo: distribuição portátil e autónoma, apenas com o frontend SDL.

A otimização atual usa o perfil de compilação `i686`, API Windows XP (`0x0501`) e opções GCC `-march=prescott -mtune=prescott -mfpmath=sse`. Isto direciona o código para o processador indicado, mas não substitui testes de desempenho e estabilidade no computador real.

## Estado e validação

### Sessão anterior (branch combinada, referência)

- O trabalho dessa sessão está na branch `arena/f3c77b09-mgba-winxp` (`a82acac`), baseada originalmente em `134f58970928c8459f628e931f8ce00e70c4912f`.
- A configuração SDL foi introduzida no commit `68719a3`; o estado enviado mais recente é `69bea27`.
- O workflow [Windows XP Prescott](https://github.com/quilterrantdean/mgba-winxp/actions/runs/47652422013) terminou com sucesso. Compilou SDL 2.0.22 e mGBA para XP x86, verificou o executável e as dependências e publicou o pacote. O build Qt foi restaurado da cache nessa execução, não reconstruído desde o início.
- O artefacto dessa sessão ainda era combinado: incluía `mgba.exe`, `mgba-sdl.exe` e runtime Qt.

### Esta sessão (branch SDL-only)

- Branch `arena/cd0b18d6-mgba-winxp`, base limpa `134f589` (= `master` atual, já atualizado com o upstream). Não houve merge da branch combinada: portação seletiva apenas de XP/SDL, sem nenhum ficheiro Qt.
- Decisões acordadas antes de portar: (1) **só o validado** — sem proporção/escala inteira nova, imagem continua esticada à janela; (2) **renderer automático** D3D+vsync → D3D → software, sem opção no INI; (3) executável `mgba-sdl.exe`, artefacto `mgba-sdl-windows-xp-i686-prescott`; (4) **um só workflow** XP nesta branch (`.github/workflows/windows-xp-sdl-prescott.yml`, trigger `push` limitado a esta branch) — o workflow combinado Qt+SDL anterior não foi portado, para não correr build Qt desnecessariamente. Perfil de features/LTO mantido igual ao validado, só com `BUILD_QT=OFF`.
- O workflow **não executa os programas num Windows XP real**. A GeForce FX 5200 e o Pentium 4 ainda precisam de teste físico.

## Configuração portátil SDL

Ficheiros criados:

- `res/mgba-sdl-config.ini` — modelo de configuração, distribuído como `config.ini` ao lado do executável.
- `res/mgba-sdl-portable.ini` — contém `[portable] path=.` e é distribuído como `portable.ini` para manter os dados/configuração no diretório do pacote.

O modelo tem 42 opções ativas em `[ports.sdl]`, 10 bindings de teclado em `[gba.input.SDLK]` e 18 entradas de controlador em `[gba.input.SDLC]`. Abrange BIOS, vídeo, áudio, velocidade/rewind, comportamento ao perder foco/minimizar, save states, cheats, registo e opções GB/GBA. Os caminhos de BIOS e pastas de dados e as cores de paleta são exemplos comentados.

O código SDL foi alterado para ler/aplicar também:

- `videoScale` (1–16), se a escala não tiver sido indicada na linha de comandos;
- `sampleRate`;
- volume/mute e opções de fast-forward ao segurar Tab;
- flags de dados adicionais dos save states;
- pause e mute ao perder foco ou minimizar;
- nomes SDL para bindings de teclado e botões de controlador.

As opções de filtragem, mistura de frames e escala OpenGL não estão no modelo XP, porque não têm efeito neste build sem o backend OpenGL do mGBA. Os bindings por nome e as opções de runtime foram compilados, mas ainda não foram testados no XP com teclado/controlador.

## Vídeo, renderer e VSync

### Escolha da API

Não existe opção no `config.ini` para escolher Direct3D, OpenGL ou software. No workflow XP, o backend OpenGL/GLES do mGBA está desativado (`BUILD_GL`, `BUILD_GLES2`, `BUILD_GLES3` e `USE_EPOXY` desligados). O SDL 2.0.22 é compilado estaticamente com DirectX/renderer D3D e XInput; OpenGL, GLES e Vulkan do SDL estão desligados.

O frontend usa o renderer SDL2 e deixa o SDL escolher o driver (`SDL_CreateRenderer` com seleção automática). O código tenta, por ordem:

1. renderer acelerado com `PRESENTVSYNC`;
2. renderer acelerado sem VSync;
3. renderer por software.

Assim, o build inclui suporte Direct3D, mas a escolha efetiva é automática; o ficheiro INI não a controla.

### `videoSync` não é o VSync do renderer

`videoSync=0/1` controla a sincronização interna dos frames do mGBA. Não força nem desativa o VSync da apresentação SDL. O pedido de VSync do renderer é feito automaticamente na primeira tentativa e há fallback sem VSync.

### Estado no commit 6d17883: fullscreen, proporção e escala inteira

No renderer SDL dessa revisão, a textura é desenhada para a área completa da janela. Em fullscreen, isto pode esticar a imagem à proporção do monitor. Não havia, nesse commit, uma opção funcional para manter a proporção nem para escala inteira. `videoScale` controlava o tamanho inicial da janela; não resolvia a escala em fullscreen.

A decisão da portação inicial foi adiar a alteração e manter o stretch até uma sessão posterior. A continuação abaixo regista a decisão atual e a implementação SDL2.

## Crash e recolha de diagnóstico

Foi corrigido um risco de crash ao fechar o renderer SDL por software: `outputBuffer` aponta para memória pertencente à textura bloqueada pelo SDL, não memória alocada com `malloc`. A rotina de fecho chamava `free(outputBuffer)` quando a escala era maior que 1; essa libertação foi removida. É um defeito concreto corrigido, mas **não foi confirmado que fosse a causa do crash anteriormente relatado**.

Na branch combinada, os eventos tablet/Wintab do Qt foram desativados como diagnóstico; a relação com o crash não foi confirmada. Essa alteração é específica do Qt e não deve ser portada para uma branch SDL-only sem necessidade.

Para recolher dados com o Dr. Watson no XP:

- `Number of Instructions`: 20; `Number of Errors To Save`: 10 (20 se houver muitas tentativas).
- `Crash Dump Type`: `Full`, se houver espaço. O dump pode conter dados do jogo/save na memória; considerar isso antes de o partilhar.
- Ativar `Dump Symbol Table`, `Dump All Thread Contexts` e `Create Crash Dump File`. A notificação visual é opcional.
- Usar, por exemplo, `C:\drwatson`; guardar o log e `user.dmp` após uma reprodução. Copiar/renomear os ficheiros antes de repetir, pois o dump pode ser substituído e o log pode ser anexado.

## Próximos passos

1. ~~Usar uma base mGBA limpa e atualizada e portar seletivamente só XP/SDL.~~ Feito nesta branch.
2. ~~Remover do workflow Qt/bibliotecas/ficheiros Qt; um só workflow SDL.~~ Feito: `.github/workflows/windows-xp-sdl-prescott.yml`, artefacto `mgba-sdl-windows-xp-i686-prescott` só com `mgba-sdl.exe`.
3. Proporção/escala inteira foram adiadas na portação inicial; a implementação da continuação está em `src/platform/sdl/sw-sdl2.c` e deve ser validada pela CI e no hardware XP antes de anunciar o comportamento como confirmado.
4. Testar no equipamento: arranque, Direct3D e fallback software, fullscreen, som, teclado/controlador, fast-forward, focus/minimização, save/load e encerramento sem crash.
5. Guardar o log do Dr. Watson e, se necessário, o dump da reprodução do crash.
6. Se esta branch for fundida para `master`, retirar o filtro `branches:` do trigger `push` do workflow para ele voltar a correr em pushes para master.


## Retorno do teste físico: F12 / ausência de .sav

- Reportado no XP: F12 mostra `Failed to take screenshot`; `.sav` não é
  criado; restantes function keys parecem não fazer nada.
- Defeito reproduzido no parser: `separatePath("C:\roms\game.gba", ...)`
  só reconhecia `/` e devolvia pasta `.` e basename `C:\roms\game`.
  Os destinos de `.sav`, `.ssN` e PNG podiam assim conter um caminho
  Windows inteiro num nome relativo, impedindo a criação dos ficheiros.
- Corrigido em `src/util/vfs.c`: ambos os separadores no Windows, último
  separador em caminhos mistos, raiz de drive preservada e extensão
  procurada apenas no nome do ficheiro. POSIX continua a aceitar `\`
  como carácter normal num nome.
- Testes adicionados à suite VFS (`separatePaths`): 13 casos Windows / 6
  POSIX. A função e o corpo do teste foram também compilados isoladamente
  com GCC local, ramos Windows/POSIX, ASan/UBSan; passaram. Isto verifica
  o parser, não executa a build Win32 nem testa permissões no XP.
- SDL avisa agora se não conseguir abrir o battery save; save/load de
  estados também avisa quando nem sequer consegue abrir o ficheiro.
- Documentação corrigida: Shift+F1–F9 guarda, F1–F9 carrega; Ctrl+F é
  fullscreen, não F11 (debugger desligado). `.sav`/estados/PNG por omissão
  ficam junto do ROM; `portable.ini` por si só só redireciona configuração.
- Falta repetir o teste físico com a nova build para confirmar se este
  defeito explica o caso reportado. Se persistir, recolher comando de
  arranque/caminho do ROM, caminhos ativos do INI e mensagens da consola.


## Retorno seguinte: pastas junto do emulador, Ctrl/Tab/rewind

- Utilizador confirmou funcionamento com os cinco paths `.\Saves`,
  `.\States`, `.\Screenshots`, `.\Patches`, `.\Cheats`. Agora são ativos
  no modelo e as pastas incluídas no ZIP. Não migrar nem apagar saves antigos.
- Leitura do handler: Num/Caps Lock bloqueavam Ctrl+F/P/N/R; corrigido
  removendo esses bits antes do teste de modificadores. Comandos one-shot
  deixam de repetir ao manter tecla; fullscreen verifica retorno SDL2.
- Backslash é frame advance e pausa, Backquote era rewind. Novo `rewindKey`
  configurável, F10 no modelo; fallback Backquote sem opção. Ctrl+P retoma
  após frame advance, cancelando callback pendente. Perda de foco cancela rewind.
- Tab já removia espera do core, mas renderer mantinha VSync. Agora loop
  SDL2 tenta suspender/restaurar VSync de apresentação (se originalmente ativo)
  e regista falhas; desempenho/driver XP ainda não confirmados.
- Novo guia detalhado `doc/windows-xp-sdl-usage.md`, referências explícitas
  a funções/código, copiado para `GUIA.txt` BOM/CRLF no pacote. Corrigidas
  as instruções de pastas, atalhos, holds/releases e recuperação de pausa.
- Teste `scripts/test-sdl-shortcuts.py`: compila handler real com stubs,
  verifica dispatcher SDL2; incluído no workflow único. Não simula driver/XP.


## Rewind: crash reportado ao esgotar histórico pouco após arranque

- Observação do utilizador, não debug: manter rewind após ~1s de jogo pode
  produzir `Illegal opcode`, `Jumped to invalid address`, `The game crashed!`.
  Com mais histórico, pode chegar ao limite e ficar parado corretamente.
- Reproduzida corrupção sintética **antes da correção**, sem ROM: quatro
  captures concluídas + uma pendente, restore até vazio, frames devolvidos
  valores-base 300,384,484 em vez de 300,200,100,0.
  `ready` não era tratado antes de append/restore: snapshots já trocados,
  mas patches/índices ainda da captura anterior. Agora ambos concluem diff
  pendente sob mutex e limpam `ready`; worker vê que já não há trabalho.
- Índice `current` explicitamente inicializado; resultado de load propagado.
- Encontrado segundo defeito real no patch: tail usava ponteiros uint32_t
  para ler/escrever bytes e não reinicializava offset de um novo extent
  final. ASan reproduziu heap-buffer-overflow num diff de 3 bytes. Corrigido
  diff e apply para tails bytewise, offsets não alinhados e bounds de extents;
  bulk XOR mantém blocos de 16 bytes.
- Testes novos `scripts/test-rewind.py` + `scripts/tests/rewind-regression.c`,
  fontes reais rewind/patch/VFS, serializer sintético, ASan/UBSan, quatro
  padrões em tamanhos 0..1055, worker pendente determinístico/worker POSIX
  real, histórico vazio/1/2/60/620 capturas, capacidade 1/8/600, wrap,
  esgotamento repetido, retoma/ramificação, snapshots de tamanho variável, lotes e falha de load. Passam.
- Testes no workflow único existente, guia atualizado. Falta confirmar o
  cenário reportado no XP/Prescott/FX 5200; não foi executado o ROM aqui.
  Testar com backup de saves; até lá, `rewindEnable=0` e reiniciar é contorno.


## Confirmação de rewind no XP e aviso do slot 4 ao fechar

- Após a build `25e1db0` / run `47663473898`, utilizador confirmou: "ok, funciona".
- Novo relato: `State 4 failed to load: state file missing or unreadable`
  ao fechar, tanto pela cruz como Alt+F4.
- Causa demonstrável no handler para Alt+F4: o ramo de estados aceitava
  quaisquer modificadores, usando só presença de Shift para distinguir
  save/load. Alt+F4 podia carregar slot 4 (e Shift+Alt+F4 guardar!).
- Corrigido: estados aceitam apenas sem modificadores ou Shift (Num/Caps
  continuam ignorados). Handler ignora eventos de teclado após core deixar
  de estar ativo. Avisos reais de falha de load não foram removidos.
- Teste do handler estendido: F1–F9 com Alt/Ctrl/GUI e combinações Shift,
  quatro estados de Num/Caps, keydown/keyup e eventos após fecho. Passa.
- `SDL_QUIT` pela cruz não chama load. Não foi reproduzida a origem exata
  desse caso na máquina; a proteção contra teclas em fila cobre apenas
  eventos posteriores ao pedido de fecho. Confirmar com build corrigida.


## Continuação SDL2: proporção e integer scaling

- A branch ativa foi fast-forwarded de `134f589` para `6d17883`; a branch
  de origem continua intacta. Esta implementação fica apenas na continuação.
- Decisões do utilizador: funcionar em várias resoluções sem modo hardcoded;
  escala inteira uniforme (mesmo fator X/Y); proporção e integer scaling
  ligados por omissão; se nem 1× couber, reduzir proporcionalmente; usar
  `SDL_RenderSetLogicalSize` / `SDL_RenderSetIntegerScale`.
- `sw-sdl2.c` consulta o tamanho da textura e a saída atual do renderer.
  Recalcula o integer scale após eventos de resize/fullscreen. Se a saída for
  menor que a textura, desliga temporariamente integer scaling para manter
  o logical size e obter downscale fracionário. Limpa a saída a preto antes
  de desenhar, para as barras ficarem estáveis.
- `main.c` define os defaults para SDL2 >= 2.0.5; o INI distribuído explicita
  `lockAspectRatio=1` e `lockIntegerScaling=1`. Ambos desligados mantêm stretch;
  integer ligado implica proporção.
- `scripts/test-sdl-scaling.py` testa a seleção automática/solicitada do fator
  para dimensões GBA/GB, saídas 4:3, 5:4 e widescreen, retângulos centrados,
  clamp e fallback abaixo de 1×. Ativado no workflow XP. Testes locais de scaling,
  atalhos e rewind passaram.
- A run GitHub Actions `47668578367` para `3c25472` passou: os três testes
  (scaling, atalhos, rewind), build cruzada SDL2 2.0.22, verificação PE/imports
  XP e publicação do artefacto terminaram com sucesso em 2m28s. A anotação
  Node.js 20 das actions é aviso, não falha.
- Continua pendente o teste físico D3D/software no Prescott/FX 5200; a CI não
  substitui a verificação visual no XP.
- Seguimento pedido pelo utilizador: argumentos explícitos `-1`…`-8` / `--scale X`
  definem também um fator fullscreen. Se o pedido couber, desenha nesse fator;
  se for maior que o máximo, limita ao maior fator que cabe. Sem argumento,
  mantém o máximo automático. `videoScale` do INI continua a afetar só a janela.
  Quando nem 1× cabe, mantém-se o fallback fracionário já acordado.
- Pedido do utilizador para o OSD: medir FPS real/% da velocidade via frame
  counter do core (não apresentações), atualização a cada 500 ms; mostrar no
  title bar em janela e num canto da saída física em fullscreen, preferindo as
  barras pretas. Implementado; `fpsCounter=1` é o padrão. O custo maior
  encontrado era limpar a saída inteira a cada frame; agora preenche só as
  barras de letterbox. Commit `12d8b68` e notas `96c2309`; CI `47679751752` e
  `47680084204` passaram testes, build SDL2 2.0.22, verificações PE/imports e
  publicação. Visual XP/Prescott real continua por confirmar.
- Follow-up: `muteOnRewind` (default 0) soma-se corretamente a mute global,
  janela e fast-forward. O OSD alterna por Ctrl+F8; F8 continua load-state e
  Shift+F8 save-state. Reatribui-se com `fpsCounterKey` (nome de tecla SDL).
  INFO logs agora dizem renderer/flags e driver/formato áudio; `logLevel=15`
  permite diagnóstico. SDL seleciona DirectSound por padrão sem override e
  abre o dispositivo Windows predefinido; a emulação e resampling sinc (16
  taps/canal) continuam CPU-side, sem offload Audigy relevante. Testes locais
  de atalhos/OSD/scaling/rewind passaram; CI `47683405618` passou cross-build
  XP SDL2, testes e verificações PE/imports. Performance variável não foi
  localizada sem dados da máquina: usar Ctrl+F8 para A/B do OSD, depois
  `rewindEnable=0` (reiniciar) e recolher os INFO logs. Não há display/Windows XP
  neste sandbox para benchmark ou verificação visual.
- Follow-up pedido: esconder o cursor apenas em fullscreen após 2 s sem atividade
  do rato; mover/clicar/roda e foco/toggle voltam a mostrá-lo; `cursorHideDelay`
  configura segundos (0 desativa). Diagnóstico de log vazio: INI padrão tem
  `logLevel=7` (filtra INFO) e `logToFile=0`; ativar ficheiro requer ambos
  `logToFile=1` e `logLevel=15`, e `logFile` é relativo à pasta de trabalho.
  As mensagens INFO estão em `src/platform/sdl/sw-sdl2.c` (renderer) e
  `src/platform/sdl/sdl-audio.c` (áudio). Logger agora fecha o VFile ao sair e
  avisa na consola se não conseguir abrir o ficheiro.
- Follow-up aprovado: `sdlRenderer=auto|direct3d|software`. Auto preserva a
  prioridade acelerado+VSync → acelerado → software; `direct3d` usa o driver
  SDL D3D (sem VSync como fallback apenas de apresentação, sem trocar backend),
  `software` seleciona o renderer SDL software. Seleção forçada falhada aborta
  a criação do renderer. OpenGL continua indisponível na build XP: mGBA e SDL
  foram compilados sem esse backend. O log INFO confirma o driver real.

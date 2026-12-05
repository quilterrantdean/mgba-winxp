# Build Windows XP 32-bit / Pentium 4 Prescott

O workflow [`.github/workflows/windows-xp-prescott.yml`](../.github/workflows/windows-xp-prescott.yml)
compila uma versão portátil do mGBA para Windows XP de 32 bits. É executado em
pushes, pull requests e também manualmente (`workflow_dispatch`); o artefacto
fica disponível no separador **Actions** com o nome
`mgba-windows-xp-i686-prescott`.

## Alvo e otimizações

- MinGW-w64/GCC `i686`, executável PE de 32 bits.
- API do Windows limitada a XP (`WINVER` e `_WIN32_WINNT` em `0x0501`). O
  código já não eleva silenciosamente o alvo mínimo para Windows 7.
- `-march=prescott -mtune=prescott -mfpmath=sse`, Release e LTO. O binário
  requer SSE3; Pentium 4 Prescott com HT é o alvo, não Pentium 4 Northwood ou
  CPUs sem SSE3.
- SDL 2.0.22 é compilado estaticamente com o alvo XP. O mGBA tenta usar o
  renderer acelerado Direct3D e recorre ao renderer por software quando não
  existe um renderer acelerado disponível.
- O core também é ligado estaticamente, assim como os runtimes MinGW. Continuam
  a ser usadas DLLs do próprio Windows.

O artefacto inclui `mgba.exe` e os avisos de licença SDL2, zlib, libpng, inih,
SQLite, LZMA e mGBA. ZIP, PNG/savestates, SQLite e LZMA usam as cópias incluídas no repositório;
Qt, OpenGL, FFmpeg, Lua, Discord RPC e debugger ficam desativados para reduzir
as dependências deste alvo legado.

## Alterações de compatibilidade

O alvo antigo do cabeçalho comum forçava `_WIN32_WINNT` para Windows 7. O perfil
XP agora pode selecionar XP explicitamente. O caminho da pasta de configuração
usa `SHGetFolderPathW`, disponível no XP, e a camada de threading tem
implementações para XP: condition variables com eventos individuais e
inicialização única baseada em `InterlockedCompareExchange`/`Sleep`, sem importar
as APIs Vista `SleepConditionVariableCS` e `InitOnceExecuteOnce`.

## Verificação e limitações

O workflow confirma que o executável é `pei-i386`, que não depende das DLLs
SDL/MinGW e que a tabela de imports não contém um conjunto de APIs introduzidas
depois do XP. O runner de CI não arranca Windows XP; por isso, esta verificação
não substitui um teste na máquina real. Windows XP SP3 é recomendado e o teste
final deve ser feito num Pentium 4 Prescott com SSE3.

O workflow publica um executável portátil, não um instalador. O instalador
Inno Setup existente continua a exigir Windows 7 (`MinVersion=6.1`) e não faz
parte deste artefacto.

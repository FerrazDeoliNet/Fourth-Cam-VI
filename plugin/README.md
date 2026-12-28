# FourthCamFov — dynamic vehicle first-person FOV (VISE native plugin)

Parte nativa do **Fourth Cam VI-Muse**: FOV dinâmico dentro de veículos
em primeira pessoa, sem overlay, sem teclas, sem sinais de mod.
Independente de qualquer outro mod — só precisa do VISE.

## Comportamento
- Só atua em primeira pessoa **e** com o jogador sentado como motorista
  (sem mira, pausa ou loading). Fora disso, o FOV original do jogo fica
  intocado.
- Base **90° horizontais** (16:9); abre forte com aceleração forte
  (cabeça jogada pra trás, até +20°) e com a velocidade (até +10° a
  250 km/h), teto de **120°** só com velocidade muito alta e aceleração
  forte juntas; na frenagem fecha agressivo, até o piso de **70°** numa
  freada forte (~-6 m/s²).
- Suavização assimétrica: abrir ~600 ms criticamente amortecido; fechar
  na freada ~170 ms, brusco de propósito, sem degraus; voltar de baixo
  para a base de 90° após a freada ~300 ms, sem ficar fechado demais
  (v2.3.0).

## Como funciona
O slider nativo de FOV do VODKA (`first_person_fov`) só controla a câmera
F7 do próprio VODKA, não a primeira pessoa nativa do jogo que o Fourth Cam
ativa pelo botão de Visão. Por isso o plugin localiza, por padrão de bytes
único na imagem do jogo (build 1.0.2.1), a chamada final que publica o
frame da câmera a cada quadro — o FOV vertical fica em `[frame+0x50]` — e
desvia essa chamada para um trampolim mínimo que substitui o ângulo pelo
valor da curva somente enquanto os gates estão ativos. Sem gates, é
passagem direta para a função original. Se o padrão não for encontrado ou
for ambíguo, o plugin não altera nada. A chamada original é restaurada ao
desligar.

Conversão horizontal→vertical (16:9): `V = 2*atan(tan(H/2) * 9/16)`.
Ex.: 90°H → 58,7°V; 120°H → 88,5°V; 70°H → 43,0°V. O FOV original em
veículo é 43°V / 69,9°H.

Velocidade e estado do jogador vêm das natives do SDK do VISE (hashes
fixados no perfil 1.0.2.1); aceleração é a derivada suavizada da
velocidade. Log de diagnóstico limitado a 1 linha/s no `vise.log`
(prefixo `FourthCam diag`).

## Build
`./build.sh` (zig 0.15.2, alvo x86_64-windows-gnu, `-Wall -Wextra
-Werror`). O header do SDK do VISE é baixado de revisão fixada e conferido
por SHA-256.

## Instalação
Copiar `bin/FourthCamFov.asi` para a pasta `plugins/` do VODKA
(`%LOCALAPPDATA%\VODKA\plugins\`), com o jogo fechado. Para remover,
apagar o arquivo. Requer VISE ABI 1.5+ e build 1.0.2.1 do jogo; em
qualquer outra build o plugin se recusa a carregar.

<p align="center"><img src="logo.png" alt="Fourth Cam VI" width="640"></p>

# Fourth Cam VI-Muse

A mod for the VODKA port (via VISE) that adds **first person as the game's fourth camera**: near → medium → far → first person, all on the controller's View button, like a native feature. Independent from any other camera/FOV mod — VISE is the only dependency.

[Português abaixo](#português)

## Features

- **Camera cycle**: first person comes right after the farthest camera, on the View button. The V key stays with the game, for the standard cameras only.
- **Dynamic FOV in vehicles** (native plugin `FourthCamFov.asi`):
  - **90°** horizontal base in first person inside a vehicle.
  - Opens aggressively under hard acceleration (head thrown back), up to a **120°** ceiling at very high speed + acceleration.
  - Closes fast and sharp under hard braking, down to a **70°** floor, and returns to the 90° base without delay when you release the brake.
  - Outside a vehicle, in third person or aiming, FOV returns to the game's default.
- **Getting into a car** without a long black-screen transition.

## Installation

1. Have VISE installed in VODKA.
2. **Required:** in the game's settings, set the **View (Select) button to switch camera** instead of opening the map (the map stays available from the pause menu). The mod listens to the View button for the camera cycle; on the native scheme, where View opens the map, it will not work as intended.
3. Copy `fourth_cam_vi_claude.luau` to `%LOCALAPPDATA%\VODKA\scripts\`.
4. Copy `FourthCamFov.asi` to `%LOCALAPPDATA%\VODKA\plugins\`.
5. Launch the game. The script hot-reloads; the plugin loads at startup.

> If the camera gets stuck in first person, check `first_person = off` in VODKA's `settings.ini` — that key forces permanent first person and fights the cycle.

## Manually adjusting the cycle order

The script counts View-button presses (the camera-mode native does not respond on this build). To change on which press first person kicks in, edit `fourth_cam_vi_claude.luau`, find `fallback contagem` and change the number in `if press_count >= N then` (and in the `"/N"` log). Save without BOM; VISE reloads it automatically.

## Version history

### Cycle script (Luau)
- **v0.1** — First version: listens to the View button and enables native first person. The button was detected, but the camera-mode read returned empty on this build.
- **v0.2** — Press counting as fallback: every 3 presses enters first person, the next one exits. Worked on controller, in and out of cars.
- **v0.3–v0.9** — Attempts to aim the camera forward when entering a car (relative heading, continuous reset, delayed reset, body rotation). The door-closing animation overwrote every correction; there is no relative-heading setter on this build.
- **v1.0** — Single camera reset 3 s after entering, no body rotation. Mod renamed to Fourth Cam VI-Muse and published in this repository.
- **v1.1** — V key handed back to the game (standard cameras only); first person only via the View button, minimally invasive.
- **v1.2** — Camera switching approved as perfect in testing; version protected as reference. First speed-based FOV dynamics (computed in the script).
- **v1.3** — Acceleration-based dynamics in the script (head thrown back). The math ran, but no external route changed the lens — which led to the native plugin.

### FOV plugin (FourthCamFov.asi)
- **v1.0.0** — Native plugin adapted from GTA6Wheel's lens mechanism (MIT). Did not act: the pattern did not match VODKA build 0.9.2.
- **v1.1.0** — Adapted to the new lens format. Loaded, but no effect: the native lens only applies to VODKA's own camera (F7), not to the cycle's.
- **v1.2.0-diag** — Diagnostic build with per-second gate logging, which confirmed the root cause.
- **v2.0.0** — New mechanism: intercepts the final per-frame FOV write in the game image (unique pattern, refuses to act if it does not match). **Dynamic FOV working**: 90° base, 110° ceiling, 86° floor.
- **v2.1.0** — Aggressive curve requested by FerrazDeoliNet: hard acceleration up to +20°, **120°** ceiling, **70°** floor under very hard braking, 90° base.
- **v2.2.0** — Sharp braking: angle closes in ~170 ms and brake detection is 3.5× faster, no slow smoothness.
- **v2.4.0** — Head/centering groundwork: the plugin now maps the camera frame's axis matrix (right/forward/up) and can rotate the view in the final frame; on entering a vehicle in first person it reads the heading deviation and applies the opposite yaw so the camera starts closer to facing forward, without the flicker of the first attempts. Known issue: centering is not yet guaranteed in every entry — if the camera starts off-center, a small stick movement fixes it. Also documented: the View/Select button must be set to switch camera (not open the map) for the cycle to work.
- **v2.3.0** — Fast return to base: releasing the brake brings FOV back to 90° without delay.

## Notes

- VISE `.luau` files must be saved **without BOM**.
- The plugin refuses to act if the executable pattern does not match (different build), instead of poking the wrong place.
- Do not combine with another mod that intercepts the same final FOV (e.g. ultrawide).

## Credits

- **FerrazDeoliNet** — concept, in-game testing and camera/FOV calibration.
- **Muse** (Meta AI assistant) — collaborator: script and plugin code, diagnostics and documentation.

> This mod is **vibe-coded**: built in partnership between FerrazDeoliNet and Muse, iterating from real in-game testing — every version came from gameplay feedback, not a fixed plan.

---

## Português

Mod para o Port VODKA (via VISE) que adiciona a **primeira pessoa como a quarta câmera do jogo**: perto → médio → longe → primeira pessoa, tudo pelo botão de Visão do controle, como se fosse função nativa. Independente de qualquer outro mod de câmera/FOV — só depende do VISE.

## Recursos

- **Ciclo de câmeras**: primeira pessoa entra depois da câmera mais afastada, pelo botão de Visão. A tecla V continua sendo do jogo, só para as câmeras padrão.
- **FOV dinâmico em veículos** (plugin nativo `FourthCamFov.asi`):
  - Base de **90°** horizontais em primeira pessoa dentro do veículo.
  - Abre de forma agressiva na aceleração forte (cabeça jogada pra trás), até o teto de **120°** com velocidade muito alta + aceleração.
  - Fecha rápido e de forma brusca na freada forte, até o piso de **70°**, e volta ao padrão de 90° sem demora ao soltar o freio.
  - Fora do veículo, em terceira pessoa ou mirando, o FOV volta ao padrão do jogo.
- **Transição ao entrar no carro** sem tela preta longa.

## Instalação

1. Tenha o VISE instalado no VODKA.
2. **Obrigatório:** nas configurações do jogo, coloque o **botão de Visão (Select) para alternar a câmera** em vez de abrir o mapa (o mapa continua acessível pelo menu de pausa). O mod escuta o botão de Visão para o ciclo de câmeras; no esquema nativo, em que o Visão abre o mapa, ele não funciona como esperado.
3. Copie `fourth_cam_vi_claude.luau` para `%LOCALAPPDATA%\VODKA\scripts\`.
4. Copie `FourthCamFov.asi` para `%LOCALAPPDATA%\VODKA\plugins\`.
5. Abra o jogo. O script carrega por hot-reload; o plugin carrega na abertura.

> Se a câmera ficar presa em primeira pessoa, confira `first_person = off` no `settings.ini` do VODKA — essa chave força primeira pessoa permanente e briga com o ciclo.

## Ajuste manual da ordem do ciclo

O script conta apertos do botão de Visão (a leitura do modo de câmera não responde neste build). Para mudar em qual aperto a primeira pessoa entra, edite `fourth_cam_vi_claude.luau`, procure por `fallback contagem` e troque o número em `if press_count >= N then` (e no log `"/N"`). Salve sem BOM; o VISE recarrega sozinho.

## Histórico de versões

### Script do ciclo (Luau)
- **v0.1** — Primeira versão: escuta o botão de Visão e liga a primeira pessoa nativa. O botão era detectado, mas a leitura do modo de câmera retornava vazio neste build.
- **v0.2** — Contagem de apertos como reserva: a cada 3 apertos entra a primeira pessoa, o próximo sai. Funcionou no controle, dentro e fora do carro.
- **v0.3–v0.9** — Tentativas de mirar a câmera para a frente ao entrar no carro (heading relativo, reset contínuo, reset atrasado, giro de corpo). A animação de fechar a porta sobrescrevia as correções; sem setter de heading relativo neste build.
- **v1.0** — Só o reset único de câmera 3 s após a entrada, sem girar o corpo. Mod renomeado para Fourth Cam VI-Muse e publicado neste repositório.
- **v1.1** — Tecla V devolvida ao jogo (só câmeras padrão); primeira pessoa só pelo botão de Visão, mod pouco invasivo.
- **v1.2** — Troca de câmeras aprovada como perfeita em teste; versão protegida como referência. Primeira dinâmica de FOV por velocidade (cálculo no script).
- **v1.3** — Dinâmica por aceleração no script (cabeça jogada pra trás). O cálculo rodava, mas nenhuma via externa mudava a lente — o que levou ao plugin nativo.

### Plugin de FOV (FourthCamFov.asi)
- **v1.0.0** — Plugin nativo adaptado do mecanismo de lente do GTA6Wheel (MIT). Não atuou: o padrão não casava com a build 0.9.2 do VODKA.
- **v1.1.0** — Adaptado ao formato novo da lente. Carregou, mas sem efeito: a lente nativa só vale para a câmera do próprio VODKA (F7), não para a do ciclo.
- **v1.2.0-diag** — Build de diagnóstico com log por segundo dos gates, que confirmou a causa raiz.
- **v2.0.0** — Novo mecanismo: intercepta a gravação final do FOV de cada frame na imagem do jogo (padrão único, recusa se não casar). **FOV dinâmico funcionando**: base 90°, teto 110°, piso 86°.
- **v2.1.0** — Curva agressiva pedida pelo FerrazDeoliNet: aceleração forte até +20°, teto **120°**, piso **70°** em freada muito forte, base 90°.
- **v2.2.0** — Freada brusca: fechamento do ângulo em ~170 ms e detecção de freada 3,5× mais rápida, sem suavidade lenta.
- **v2.4.0** — Base de cabeça/centralização: o plugin agora mapeia a matriz de eixos da câmera (direita/frente/cima) e gira a vista no frame final; ao entrar no veículo em primeira pessoa, lê o desvio de direção e aplica o giro contrário para a câmera nascer mais perto da frente, sem as flickadas das primeiras tentativas. Problema conhecido: a centralização ainda não é garantida em toda entrada — se nascer fora do centro, um toque no analógico resolve. Também documentado: o botão Visão/Select precisa estar configurado para alternar a câmera (não abrir o mapa) para o ciclo funcionar.
- **v2.3.0** — Retorno rápido ao padrão: ao soltar o freio, o FOV volta aos 90° sem demora.

## Notas

- Arquivos `.luau` do VISE devem ser salvos **sem BOM**.
- O plugin recusa atuar se o padrão do executável não casar (build diferente), em vez de mexer no lugar errado.
- Não combine com outro mod que intercepte o mesmo FOV final (ex.: ultrawide).

## Créditos

- **FerrazDeoliNet** — idealizador, testes em jogo e calibração da câmera/FOV.
- **Muse** (assistente de IA da Meta) — colaborador: código do script e do plugin, diagnóstico e documentação.

> Este mod é **vibecodado**: foi construído em parceria entre FerrazDeoliNet e Muse, iterando a partir de testes reais no jogo — cada versão nasceu de um retorno de gameplay, não de um plano fechado.

# Fourth Cam VI-Muse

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
2. Copie `fourth_cam_vi_claude.luau` para `%LOCALAPPDATA%\VODKA\scripts\`.
3. Copie `FourthCamFov.asi` para `%LOCALAPPDATA%\VODKA\plugins\`.
4. Abra o jogo. O script carrega por hot-reload; o plugin carrega na abertura.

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
- **v2.3.0** — Retorno rápido ao padrão: ao soltar o freio, o FOV volta aos 90° sem demora.

## Notas

- Arquivos `.luau` do VISE devem ser salvos **sem BOM**.
- O plugin recusa atuar se o padrão do executável não casar (build diferente), em vez de mexer no lugar errado.
- Não combine com outro mod que intercepte o mesmo FOV final (ex.: ultrawide).

## Créditos

- **FerrazDeoliNet** — idealizador, testes em jogo e calibração da câmera/FOV.
- **Muse** (assistente de IA da Meta) — colaborador: código do script e do plugin, diagnóstico e documentação.

> Este mod é **vibecodado**: foi construído em parceria entre FerrazDeoliNet e Muse, iterando a partir de testes reais no jogo — cada versão nasceu de um retorno de gameplay, não de um plano fechado.

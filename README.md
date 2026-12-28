# Fourth Cam VI-Muse

Mod para VISE/VODKA que adiciona a **primeira pessoa nativa como uma etapa do ciclo do botão de Visão** do controle: perto → médio → longe → primeira pessoa → perto...

## Como funciona
- Escuta o botão de Visão (BACK/VIEW/SELECT/SHARE/TOUCHPAD) e a tecla V.
- Na câmera mais longe, apertar Visão liga a primeira pessoa nativa; apertar de novo desliga e o ciclo continua.
- Ao entrar num veículo em primeira pessoa, aplica um reset único de câmera após a animação de entrada.

## Instalação
1. Tenha o VISE instalado no VODKA.
2. Copie `fourth_cam_vi_claude.luau` para a pasta `scripts/` do VODKA.
3. Abra o jogo. O hot-reload do VISE carrega o script automaticamente.

## Notas
- Arquivos `.luau` do VISE devem ser salvos **sem BOM**.
- O FOV de primeira pessoa pode ser ajustado no mod vi-firstperson (multiplicador sobre a base de ~49,6° verticais).

Por Jonata & Muse.

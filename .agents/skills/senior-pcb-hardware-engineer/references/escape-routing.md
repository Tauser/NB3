# Fanout e escape routing

Planeje saída dos pinos, vias, canais e referências **por encapsulamento** antes
de rotear o resto.

| Encapsulamento | Estratégia |
|---|---|
| QFN/DFN com EP | pinos saem para fora na camada de topo; EP com vias térmicas (matriz conforme datasheet, tented ou plugged para não roubar solda); GND do EP é o retorno principal — não fragmentar com trilhas internas sob o CI |
| QFP | escape alternando dentro/fora; vias fora do corpo; desacoplamento nos cantos |
| BGA | dog-bone para pitch ≥0,8 mm com via mecânica; pitch ≤0,5 mm pode exigir via-in-pad/microvia → só após confirmar capacidade e custo no perfil |
| LGA/módulos (ex.: módulos ESP32) | respeitar keepout de antena; pads de GND com vias próximas; não passar sinais sob a antena |
| WLCSP | via-in-pad/microvia quase sempre necessários; avaliar se outro encapsulamento atende antes |
| Conectores fine-pitch (FPC 0,5 mm) | trilhas saem retas, largura ≤ pad; vias fora da área do conector; pares diferenciais simétricos desde o pad |

## Regras

- Fanout de alimentação primeiro: pino → cap → via no plano.
- Agrupar vias de barramento em linha, deixando canais para os vizinhos.
- Verificar a largura mínima que passa entre pads com o clearance do perfil
  (`pcb_calc_padstack`, perfil `design_targets`).
- Microvia, via-in-pad e cegas/enterradas: tecnologia especial → exceção
  registrada com custo e fabricante (ver [dfm.md](dfm.md)).

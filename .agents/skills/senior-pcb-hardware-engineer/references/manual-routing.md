# Roteamento planejado ("manual") (DR4)

"Manual" = **planejamento e controle individual de cada conexão**, não
movimento de mouse. Push-and-shove, scripts e `route_plan` são permitidos para
executar uma topologia planejada e verificável. Autorouter global
(`pcb_autoroute`) não é resultado de engenharia; pode servir só para medir
roteabilidade de uma alternativa de placement, descartado em seguida.

## Antes da primeira trilha

1. Stackup e regras definidos (DR2, [stackup-impedance.md](stackup-impedance.md)).
2. **Classes de rede** definidas (`templates/net-class-definition.md`): para
   cada classe — largura, clearance, via, plano de referência, comprimento,
   impedância, topologia, restrições, criticidade, prioridade.
3. Estratégia de camadas (ex.: 4L Sig/GND/PWR/Sig: L2 GND contínuo; L1 sinais
   críticos; L4 sinais restantes em direção ortogonal à L1).
4. Corredores planejados entre regiões; fanouts planejados.
5. Plano de roteamento (`templates/routing-plan.md`) aprovado pelo Lead.

## Classes típicas

Alimentação principal, secundárias, GND, potência (motor/servo), RF, clocks,
pares diferenciais (USB, MIPI), alta velocidade, memória (PSRAM/flash), áudio
(I2S, analógico), analógico sensível, comunicação (I2C, SPI, UART, CAN),
controle, reset, interrupções, programação/debug, baixa velocidade.

## Ordem de roteamento (adaptar à topologia)

1 hot loops e potência crítica · 2 RF · 3 clocks/cristais · 4 pares
diferenciais · 5 alta velocidade · 6 memórias · 7 analógico sensível ·
8 alimentação · 9 barramentos digitais · 10 controle · 11 baixa velocidade ·
12 refinamento de polígonos.

## Loop de roteamento (por rede ou grupo)

1. Selecionar a rede/grupo. 2. Consultar regras (`pcb_find_dominant_rule`,
`pcb_get_rule_properties`). 3. Avaliar obstáculos. 4. Planejar camada e
trajetória. 5. Avaliar o caminho de retorno (plano contínuo sob a trilha; via
de retorno ao trocar de referência). 6. Criar trilhas e vias
(`pcb_place_tracks`, `pcb_place_vias`, ou `route_plan` + aplicação). 7. Verificar
conectividade (`pcb_get_unrouted_nets`). 8. DRC local (`pcb_smart_drc` /
`pcb_run_drc` com escopo). 9. Avaliar impacto nos vizinhos. 10. Refinar
placement se necessário. 11. Registrar exceções. 12. Próxima rede.

Congestionamento → considerar realocar componentes **antes** de mais vias e
desvios.

## Regras geométricas

45° (ou arcos) como padrão; trajetórias diretas; sem zigue-zague, segmentos
redundantes ou curtos, stubs, vias sem função, trocas de camada arbitrárias,
ângulos agudos, neck-down sem justificativa (permitido só na entrada de pad
fine-pitch, registrado); barramentos paralelos e organizados quando
eletricamente adequado; espaçamento coerente; transições de largura suaves;
preservar retorno; avaliar acoplamento.

Verificações determinísticas: `scripts/analyze_routing.py` (ângulos, segmentos
curtos, transições de largura, vias e trocas de camada por rede, comprimento
por classe) e, no Altium, `audit_find_acute_angles`,
`audit_find_inconsistent_track_widths`, `audit_find_via_antennas`,
`audit_find_signal_vias_without_return`, `pcb_route_review`.

## Reconstrução de placa existente

Ver `workflows/complete-pcb-redesign.md`. Nunca remover todo o cobre sem backup,
baseline e plano de recuperação; remover seletivamente (`pcb_unroute` por rede
ou classe) e reconstruir por blocos.

## Vias e polígonos

Avaliar diâmetro/furo/anel vs perfil; capacidade de corrente (várias vias em
paralelo para potência); aspect ratio; vias de retorno junto a trocas de
camada de sinais rápidos; vias térmicas sob EPs; stitching ao longo de bordas e
de áreas RF; tenting; via-in-pad só com capacidade e custo verificados; ilhas de
cobre removidas; thermal relief vs conexão sólida decidida por função
(soldagem vs corrente/térmica); copper balance entre camadas; continuidade dos
planos; repour e revisão após cada mudança. Reduzir vias nunca é objetivo
isolado — vias de retorno, potência e térmicas são preservadas.

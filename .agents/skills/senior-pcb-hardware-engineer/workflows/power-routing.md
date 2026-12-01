# Workflow: power-routing

**Entradas**: power tree, budget com correntes por ramo, layout de referência dos
conversores (datasheet).
**Pré-condições**: placement dos conversores conforme o datasheet; Preparação
segura.
**Ferramentas**: `pcb_calc_trace_width_for_current`, `pcb_calc_thermal_vias`,
`pcb_place_tracks`, `pcb_place_polygon*`, `pcb_place_via_array`,
`pcb_place_stitching_vias`, `pcb_repour_polygons`, `pcb_get_pour_copper`,
`pcb_set_track_width`, `pcb_layout_audit` (loop_audit, pad_entry);
`scripts/hwlib/calc.py` (largura, queda de tensão, vias),
`check_layout_rules.py` (PW-001/002, DC-*, TP-001 com `power_paths`).

## Sequência

1. Por trilho: corrente contínua e de pico, ΔT alvo, queda admissível → largura
   (trilha ou pour) e número de vias por transição (calc + registro).
2. Hot loops dos chaveados primeiro, na camada do componente, sem vias no loop
   quando o datasheet assim mostrar; switch node mínimo.
3. Feedback (Kelvin) a partir do ponto de regulação.
4. Distribuição: entrada → proteção → conversores → cargas; pours com largura
   real nos gargalos (medir o pescoço, não a área).
5. Retorno: GND contínuo; vias de GND junto a cada pad de potência e capacitor.
6. Vias térmicas em EPs.
7. Repour; verificar ilhas e gargalos; DRC.
8. Fechar com `check_layout_rules.py` (PW-001 sem erro, PW-002 revisado) e
   `pcb_layout_audit` sem `wider_than_pad` novo. `pcb_set_track_width` alarga
   a rede inteira: em CI de passo fino, deixe a entrada do pad estreita
   (≤ 1 mm) e alargue só o corpo ([layout-iteration-loop.md](layout-iteration-loop.md)).

**Evidências**: tabela trilho × largura × vias × queda calculada (`CALC`).
**Aceite**: todo elemento do caminho (trilha, via, pour, conector) dentro da
meta; hot loops conforme datasheet (`INSP` com render).
**Bloqueadores**: corrente de pico desconhecida (ex.: stall de motor) → requisito
pendente.
**Recuperação**: checkpoint; polígonos podem ser refeitos sem afetar o resto.

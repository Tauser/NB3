# Otimização de placement (DR3)

O placement deve reduzir a complexidade do roteamento **antes** da primeira
trilha.

## Alternativas

Em redesenho integral, produzir 2–3 alternativas viáveis
(`templates/placement-alternatives.md`) e comparar:

| Critério | Como medir |
|---|---|
| Cruzamentos de ratsnest | contagem no CAD / `scripts/analyze_placement.py --netlist` (estimativa por linhas de voo) |
| Comprimento de redes críticas | soma de linhas de voo (HPWL) por classe |
| Loops de corrente | área estimada dos hot loops (entrada-chave-diodo/cap) |
| Distância de desacoplamento | cap ↔ pino de alimentação (mm) |
| Fanout / congestionamento | densidade de pinos por região |
| Acessibilidade, térmica, mecânica, montagem, manutenção, organização | inspeção + checklist |

Escolher a tecnicamente superior com justificativa. Não aceitar o primeiro
layout que roteia.

## Regras de posicionamento

- Agrupar por função; passivos do mesmo CI do lado do CI que os usa.
- Desacoplamento: menor valor mais perto do pino, via de GND do cap colada ao
  pad; caminho pino→cap→via curto e na mesma face quando possível.
- Hot loops (buck: Cin–high-side–low-side/diodo; boost: Cout–chave–diodo)
  mínimos, conforme layout de referência do datasheet.
- Proteção (TVS/ESD) junto ao conector, entre o conector e o resto; a TVS vê o
  surto antes do circuito.
- Cristal colado ao MCU, sem trilhas alheias por baixo; keepout de RF preservado.
- Orientação padronizada de passivos por região (0°/90°), polaridades
  alinhadas — exceto quando prejudica o elétrico.
- Courtyards sem sobreposição; espaço para retrabalho em BGA/QFN e conectores.
- Travas de FPC e conectores acessíveis; componentes quentes afastados de
  sensores, cristais e eletrolíticos.
- Alinhamento puramente decorativo que alongue rede crítica é proibido.

## Durante o roteamento

Se um bloco exige muitas vias/desvios, voltar ao placement desse bloco antes de
insistir no cobre. Registrar a mudança.

## Ferramentas

`pcb_move_components`, `pcb_align_components`, `pcb_distribute_components`,
`pcb_check_placement_collision`, `pcb_plan_placement` (planejamento),
`pcb_snap_to_grid`. `pcb_autoplace` só como ponto de partida de exploração,
nunca como resultado final.

# Workflow: critical-signal-routing

**Entradas**: lista de redes críticas (RF, clocks, pares diferenciais, memória,
áudio analógico), requisitos de cada interface, stackup.
**Pré-condições**: impedâncias calculadas no stackup real (DR2); classes e
regras de par diferencial criadas (`pcb_create_diff_pair`, `pcb_create_net_class`).
**Ferramentas**: `pcb_calc_trace_width_for_impedance`, `design_suggest_diff_pair_traces`,
`pcb_get_differential_pairs`, `pcb_place_tracks`, `pcb_tune_length`,
`pcb_get_trace_lengths`, `pcb_calc_termination`,
`audit_find_signal_vias_without_return`, `pcb_layout_audit` (return_via,
plane_region); `check_layout_rules.py` (NS-001 com `net_roles`, KO-001 para
antena e conectores).

## Sequência

1. Para cada interface, registrar os requisitos **do padrão/datasheet**
   ([signal-integrity.md](../references/signal-integrity.md)) — sem regras
   universais de comprimento.
2. RF: linha 50 Ω, rede de casamento no pino, costura de vias, keepout.
3. Cristais/clocks: mais curtos possível, guarda de GND, nada por baixo.
4. Pares diferenciais: simétricos desde o pad, mesma camada, vias em par com vias
   de retorno, sem stubs; casamento só no limite pedido.
5. Memória/QSPI: ponto a ponto curto; terminação série se o cálculo indicar.
6. Analógico/áudio: longe de clocks e switch nodes; retorno contínuo.
7. Medir comprimentos e impedância efetiva; registrar. Toda via de sinal
   crítico com via de retorno a ≤ 40 mil (`return_via_audit`); NS-001 sem
   achado para os pares ruidoso × sensível declarados.

**Evidências**: tabela rede × requisito × medido × fonte.
**Aceite**: todos os requisitos de interface atendidos com evidência `CALC`/`INSP`;
o que exige `SIM`/`MEAS` listado como pendente.
**Bloqueadores**: requisito da interface desconhecido → consultar antes de rotear.
**Recuperação**: `pcb_unroute` da classe; checkpoint.

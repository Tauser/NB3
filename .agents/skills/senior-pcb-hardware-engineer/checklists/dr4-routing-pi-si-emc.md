# DR4 — Roteamento, PI, SI, EMC

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | Zero redes não roteadas no escopo |  |  |
| 2 | DRC completo sem violações não justificadas |  |  |
| 3 | Netlist igual à referência (compare_netlists) |  |  |
| 4 | Caminho completo de corrente dimensionado (trilha, via, pour, conector, retorno) |  |  |
| 5 | Queda de tensão dos trilhos críticos calculada |  |  |
| 6 | Hot loops e switch nodes conforme datasheet |  |  |
| 7 | Feedback e sense roteados corretamente (Kelvin) |  |  |
| 8 | Retorno contínuo sob redes críticas; vias de retorno em trocas de camada |  |  |
| 9 | Nenhuma rede crítica sobre fenda de plano |  |  |
| 10 | Impedância e requisitos de cada interface atendidos (tabela) |  |  |
| 11 | Ângulos agudos, stubs, vias sem função, zigue-zagues ausentes (analyze_routing / audits) |  |  |
| 12 | Transições de largura justificadas; neck-down só em entradas de pad registradas |  |  |
| 13 | Polígonos: sem ilhas, gargalos verificados, repour feito |  |  |
| 14 | Stitching em bordas/RF onde aplicável |  |  |
| 15 | Vias térmicas em EPs |  |  |
| 16 | Riscos EMC listados (INSP vs PEND) |  |  |
| 17 | Análise térmica dos componentes de potência |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

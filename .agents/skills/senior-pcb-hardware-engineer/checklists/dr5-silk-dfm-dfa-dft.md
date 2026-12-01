# DR5 — Serigrafia, DFM, DFA, DFT

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | Design system aplicado (alturas, espessuras, hierarquia) |  |  |
| 2 | Textos >= mínimo do fabricante; nenhum sobre pad/máscara |  |  |
| 3 | Conectores identificados pela função; pino 1 e polaridades |  |  |
| 4 | Revisão e código da placa presentes |  |  |
| 5 | Serigrafia revisada no 3D e nos Gerbers |  |  |
| 6 | Nenhuma marca regulatória sem evidência |  |  |
| 7 | validate_manufacturing sem violação de fab_limits |  |  |
| 8 | Exceções abaixo de design_targets registradas |  |  |
| 9 | Fiduciais conforme montador |  |  |
| 10 | Rotações e origens PnP conferidas |  |  |
| 11 | Paste em EPs e DNP sem pasta |  |  |
| 12 | MSL e componentes altos avaliados |  |  |
| 13 | Cobertura de TPs calculada; sem stubs em sinais críticos |  |  |
| 14 | Mapa de diagnóstico / serviceability |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

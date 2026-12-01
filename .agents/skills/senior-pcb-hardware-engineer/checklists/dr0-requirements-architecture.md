# DR0 — Requisitos e arquitetura

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | Finalidade e casos de uso descritos |  |  |
| 2 | Ambiente (temperatura, umidade, manuseio) definido ou marcado DESCONHECIDO |  |  |
| 3 | Requisitos classificados (obrigatório/preferencial/opcional/desconhecido/pendente) com fonte |  |  |
| 4 | Requisitos mecânicos: dimensões, altura, fixação, interfaces fixas |  |  |
| 5 | Interfaces e conectores listados com função, nível e corrente |  |  |
| 6 | Power tree completa (fontes, proteções, conversores, cargas) |  |  |
| 7 | Power budget calculado com picos, inrush e stall (script) |  |  |
| 8 | Cenários de falha de alimentação avaliados (backfeed, inversão, brownout, curto, conector) |  |  |
| 9 | Sequenciamento e estratégia de reset definidos |  |  |
| 10 | Mapa de GPIO preliminar com straps e domínios de tensão |  |  |
| 11 | Requisitos regulatórios identificados (segurança, EMC, rádio) com responsável |  |  |
| 12 | Perfil de fabricação e montador escolhidos; classe IPC alvo |  |  |
| 13 | Estratégia de testes, recuperação e manutenção definida |  |  |
| 14 | Riscos iniciais registrados (entrada do DFMEA) |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

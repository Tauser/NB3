# DR6 — Liberação de fabricação

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | Nenhum P0/P1 aberto em todos os gates |  |  |
| 2 | ERC e DRC finais salvos |  |  |
| 3 | Esquemático ↔ PCB sem diferenças (proj_compare_sch_pcb) |  |  |
| 4 | Gerber/drill exportados e verificados (validate_manufacturing + visualizador) |  |  |
| 5 | BOM final auditada (audit_bom); DNP coerente |  |  |
| 6 | BOM × PnP × DNP consistentes (validate_release) |  |  |
| 7 | Stackup, impedâncias e notas de fabricação |  |  |
| 8 | Assembly e fabrication drawings |  |  |
| 9 | STEP exportado |  |  |
| 10 | Alternativas aprovadas listadas |  |  |
| 11 | Bring-up e plano de testes presentes |  |  |
| 12 | Release manifest com hashes validado |  |  |
| 13 | Revisão da placa = silk = manifest = histórico |  |  |
| 14 | Nenhum pedido ou compra feito pelo agente |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

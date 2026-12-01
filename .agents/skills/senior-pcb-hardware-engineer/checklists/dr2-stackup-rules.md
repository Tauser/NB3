# DR2 — Stackup e regras

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | Número de camadas justificado |  |  |
| 2 | Stackup publicado pelo fabricante escolhido (material, dielétricos, cobre) |  |  |
| 3 | Referência de cada camada de sinal definida |  |  |
| 4 | Impedâncias calculadas no stackup real (ferramenta registrada) |  |  |
| 5 | Classes de rede definidas (largura, clearance, via, referência, prioridade) |  |  |
| 6 | Regras do CAD = design_targets efetivos do perfil (nenhuma no limite do fabricante sem exceção) |  |  |
| 7 | Pares diferenciais e regras de comprimento só onde a interface exige |  |  |
| 8 | Regras de polígono (conexão, relief, ilhas) definidas |  |  |
| 9 | Exceções locais registradas |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

# DR1 — Esquemático, componentes e cálculos

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | ERC sem erros não justificados |  |  |
| 2 | Cada CI conferido contra o circuito de aplicação do datasheet (revisão registrada) |  |  |
| 3 | Pinos não usados tratados conforme datasheet; No-ERC intencional |  |  |
| 4 | Straps, enables, resets e gates com estado seguro na partida |  |  |
| 5 | Desacoplamento por pino e bulk por trilho |  |  |
| 6 | Proteções: entrada, ESD em interfaces externas, polaridade, sobrecorrente |  |  |
| 7 | Cálculos registrados (divisores, limites, pull-ups, dissipação) |  |  |
| 8 | WCCA dos itens críticos |  |  |
| 9 | Derating por categoria com condição real |  |  |
| 10 | MPN, fabricante, datasheet em todos os componentes montados |  |  |
| 11 | Ciclo de vida Active (ou exceção justificada); disponibilidade com data |  |  |
| 12 | Alternativas para componentes críticos classificadas (direta / com ECO) |  |  |
| 13 | Padronização de valores e encapsulamentos (audit_bom) |  |  |
| 14 | Footprints críticos validados contra datasheet |  |  |
| 15 | Pin map e interface map coerentes com o firmware |  |  |
| 16 | Endereços I2C únicos e chip selects definidos |  |  |
| 17 | DFMEA completo; S>=8 com mitigação ou aceite |  |  |
| 18 | Esquemático legível: hierarquia, nomes de rede, notas |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

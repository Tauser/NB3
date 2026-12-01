# DR3 — Placement e mecânica

Use com `templates/design-review.md`. Método: `references/review-methodology.md`.

Estado de cada item: `OK` · `RESSALVA` · `FALHA` (com P0–P4) · `NV` (não verificado) · `NA` (justificar).
Evidência: `CALC` · `SIM` · `INSP` · `MEAS` · `PEND` + referência (arquivo, ferramenta, saída).

| # | Item | Estado | Evidência |
|---|---|---|---|
| 1 | Baseline do placement registrado (se placa existente) |  |  |
| 2 | Floorplan por regiões com fluxos de energia e sinal |  |  |
| 3 | Componentes mecanicamente fixos travados e conferidos |  |  |
| 4 | Alternativas de placement comparadas (redesenho integral) |  |  |
| 5 | Desacoplamento junto aos pinos; hot loops mínimos conforme datasheet |  |  |
| 6 | Proteções junto às interfaces |  |  |
| 7 | Cristais, RF e keepout de antena preservados |  |  |
| 8 | Courtyards sem sobreposição; colisões 3D verificadas |  |  |
| 9 | Modelos 3D presentes ou ausências registradas |  |  |
| 10 | Conectores: alinhamento, esforço, cabo, raio de curvatura, travas FPC acessíveis |  |  |
| 11 | Furos, contorno e alturas conforme a carcaça |  |  |
| 12 | Componentes quentes afastados de sensíveis |  |  |
| 13 | Pontos de teste planejados e acessíveis |  |  |
| 14 | Orientação e organização por região (sem prejuízo elétrico) |  |  |

**Resultado**: Aprovado · Aprovado com ressalvas · Bloqueado · Não verificado · Não aplicável

**Limitações / pendências**:

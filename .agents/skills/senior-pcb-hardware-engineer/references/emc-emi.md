# EMC / EMI (DR3, DR4)

Não declarar conformidade EMC sem ensaio em laboratório. O layout reduz risco;
quem prova é o ensaio (DVT).

## Fontes e caminhos

| Tema | Diretriz |
|---|---|
| Hot loops / switch nodes | menor área possível; switch node sem cobre excedente; nada sensível por cima/baixo |
| Clocks | curtos, sobre GND, longe de bordas e conectores; reduzir slew quando o driver permite |
| Planos | GND contínuo; **não dividir GND arbitrariamente**. Domínios separados (AGND/DGND, chassi) só com justificativa elétrica e ponto de união definido |
| Bordas | sinais rápidos afastados da borda; stitching de GND ao longo da borda em placas com RF ou clocks altos |
| Cabos | toda saída de cabo é antena: filtro (ferrite/RC/common-mode) e ESD no conector; retorno junto do sinal no mesmo conector |
| ESD | TVS/ESD na entrada, caminho curto e largo ao GND, antes de qualquer outro componente |
| Antena | keepout de cobre e componentes conforme o fabricante do módulo; distância de metais e baterias |
| Blindagem | lata/shield quando o requisito pedir; prever pads de fixação |
| Filtros | entrada de alimentação (LC/π) quando o conversor exige ou cabo longo |

## Suscetibilidade

Entradas de reset, enable e interrupção com filtro/pull definidos; linhas longas
para sensores com RC; nada de nó de alta impedância em trilha longa.

## Saída

Lista de riscos EMC no DFMEA e no `templates/signal-integrity-review.md`, com
o que é `INSP` (layout) e o que fica `PEND` (pré-scan/ensaio no DVT).

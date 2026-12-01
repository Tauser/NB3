# Stackup e impedância (DR2)

## Número de camadas

Decidir por densidade, complexidade, SI, distribuição de energia, RF, EMC,
custo e fabricação. 4 camadas é ponto de partida razoável para embarcados de
complexidade intermediária (MCU com rádio, PSRAM, USB, chaveados) porque dá um
plano GND contínuo; 2 camadas atende placas simples com cuidado de retorno.
Não impor 4L a tudo; registrar a decisão.

## Arranjos de referência

| Camadas | Arranjo típico | Observação |
|---|---|---|
| 2 | Sig+GND pour / GND pour+Sig | L2 o mais contínua possível; sinais críticos em L1 sobre GND |
| 4 | Sig / GND / PWR / Sig | L2 GND sólido; sinais de alta velocidade em L1; L3 pode ser GND+pours de potência |
| 4 (alternativa) | Sig / GND / GND / Sig ou Sig / GND / Sig / Sig+pour | mais retorno para sinais nas duas faces |
| 6 | Sig / GND / Sig / PWR / GND / Sig | sinais internos entre referências |

## Definir (com o fabricante real)

Material (FR-4 Tg, Dk/Df na frequência), espessuras de dielétrico (prepreg e
core), cobre por camada, função de cada camada, referência de cada camada de
sinal, impedâncias e tolerância. **Usar o stackup publicado pelo fabricante**
escolhido (`design_list_stackups`/`design_get_stackup` no MCP, ou documento do
fabricante), não um genérico.

## Impedância

- Calcular com o stackup real: `pcb_calc_impedance` /
  `pcb_calc_trace_width_for_impedance` (IPC-2141, aproximação), ou o Layer Stack
  Manager do Altium (solver de campo) — este prevalece.
- Alvos usuais (confirmar no padrão da interface): USB 2.0 HS 90 Ω diferencial;
  single-ended 50 Ω para RF e muitos clocks.
- Tolerância de fabricação: JLCPCB ±10 % padrão (±5 % sob pedido), PCBWay ±10 %
  (ver perfis). Impedância controlada é pedida explicitamente na nota de
  fabricação.
- Mudança de camada em rede controlada → via de retorno próxima.

Saída: `templates/net-class-definition.md` com larguras por classe e o stackup
anexado. Checklist: `checklists/dr2-stackup-rules.md`.

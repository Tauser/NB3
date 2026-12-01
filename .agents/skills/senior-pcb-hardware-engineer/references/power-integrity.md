# Power integrity (DR1, DR4)

## Caminho completo da corrente

Dimensionar **todo** o caminho: conector (corrente por contato), trilhas,
vias, planos, componentes série (fusível, MOSFET de proteção, shunt) e o
**retorno**. Uma trilha larga não basta se passa por uma via única ou por um
pescoço no pad.

| Elemento | Verificação | Ferramenta |
|---|---|---|
| Trilha | largura vs corrente e ΔT; queda de tensão `R = ρ·L/(w·t)` | `check_layout_rules.py` PW-001/003 (rede resistiva), `pcb_calc_trace_width_for_current` |
| Via | corrente **por via** (divisão pela posição e resistência, não igual), parede, comprimento, resistência | PW-001 (`hwlib/pdn.py`) |
| Pescoço / entrada de pad | trecho comum na corrente do ramo, sem crédito por ser curto | PW-002 |
| Plano/pour | gargalos (pescoços entre pads/vias), ilhas, cobre sem ligação | `connectivity_report.py` (polígonos); queda dentro do plano **não** é calculada |
| Conector | corrente/contato com derating | datasheet em `rating_a_per_pin` (PW-004) |
| Retorno | caminho de GND tão bom quanto o de ida | declarar o caminho do GND como outro `power_path` (fonte e cargas no GND) |

### Como o harness segue a corrente (v2.1)

Cada `power_path` declara `source` (pads onde a corrente entra) e `loads`
(pad: ampères). O script monta o cobre da net (trilhas, vias, furos de pads
passantes, polígonos) como resistores, resolve a rede e dá a cada elemento a
corrente que passa por ele. Parâmetros assumidos e declarados no arquivo de
regras: `plating_um` (20; confirmar com a fabricante), `board_thickness_mm`,
`layer_z_mm`, `copper_inner_oz`, `ambient_c`. Polígonos entram como nó ideal.
Sem `source`/`loads` não há veredito de caminho (PW-005): a soma da net não é
corrente de ninguém.

Ponto de partida para ΔT: 10 °C (meta interna). Use IPC-2152 para correntes
relevantes; IPC-2221 é legado (ver [industrial-standards.md](industrial-standards.md)).

## Desacoplamento

- Por pino de alimentação do CI, conforme datasheet; na ausência, 100 nF por
  pino + bulk por trilho (meta interna, ajustar).
- Bulk perto da entrada de cada trilho e de cargas pulsadas (rádio, motores,
  amplificador de áudio).
- Capacitância efetiva com DC bias (ver [component-derating.md](component-derating.md)).
- Impedância alvo do PDN quando houver carga rápida: `Z = ΔV / ΔI`
  (`pcb_calc_pdn_target_impedance`).

## Conversores chaveados

Seguir o exemplo de layout do datasheet: hot loop mínimo, switch node pequeno
(área de cobre mínima, longe de sinais sensíveis e da antena), feedback roteado
a partir do ponto de regulação, longe do indutor e do switch node, GND de
potência e de sinal unidos no ponto que o fabricante indica.

## Proteções e cenários

Polaridade invertida (MOSFET P ideal, diodo), sobrecorrente (eFuse, PTC,
fusível), sobretensão/surto (TVS dimensionada à fonte), ESD em interfaces,
backfeeding (diodos/ideal-diode/load switch entre fontes; I/O para chip
desligado), inrush (soft-start, limitação), sequenciamento, brownout
(supervisor/BOD com histerese), carga de motor/servo isolada da lógica
(barramento separado ou filtro + bulk).

## Budget

`templates/power-budget.md` + `scripts/estimate_power_budget.py` (corrente de
entrada de cada conversor, dissipação de LDO, margem vs limite). Evidência
`CALC`; confirmar com `MEAS` no EVT.

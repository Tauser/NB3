# Padrão de esquemáticos (DR1)

O esquemático deve explicar o circuito sem a PCB.

## Organização

- Hierarquia funcional: uma folha por subsistema quando o circuito passa de
  ~1 folha legível (alimentação, MCU, memória, áudio, motores, interfaces, debug).
- Fluxo da esquerda (entradas/fontes) para a direita (saídas/cargas); alimentação
  em cima, GND embaixo.
- Folha de capa: diagrama de blocos, power tree, revisão, histórico, notas
  globais.
- Portas hierárquicas/off-sheet com nomes iguais à rede; evitar fios longos
  cruzando a folha.

## Nomes

- Redes nomeadas em MAIÚSCULAS com prefixo de função: `I2C0_SDA`, `SPI_LCD_SCK`,
  `VBUS_5V`, `VSYS`, `+3V3`, `+1V8`, `MOT_PWR`. Sufixo `_N` para ativo baixo
  (`RESET_N`). Nada de `Net-(U1-Pad3)` em redes que atravessam folhas.
- Símbolos de alimentação com o nome do trilho real; GNDs separados só com
  justificativa (ver [emc-emi.md](emc-emi.md)).

## Conteúdo obrigatório por componente

Designator, valor, MPN (parâmetro), fabricante, tolerância/tensão quando
relevante, DNP marcado por variante, não por apagamento.

## Notas de engenharia no esquemático

Valores calculados (divisor, Rsense, soft-start) com fórmula ou referência;
endereço I2C; pinos de strapping e estado em boot; restrições de layout
("C12 a <2 mm do pino 5", "par diferencial 90 Ω").

## Pinos

- Pinos não usados: tratados conforme datasheet (NC, GND, pull, deixar aberto) e
  marcados com No-ERC quando intencional.
- Estados seguros na inicialização: pull-up/down em enables, gates de MOSFET,
  resets, chip selects, strapping.

## Verificações (MCP quando o Altium estiver aberto)

`run_erc`/`proj_get_erc_violations`, `design_audit_schematic`,
`audit_find_unconnected_ic_pins`, `audit_find_single_pin_nets`,
`audit_find_net_label_conflicts`, `audit_find_orphan_net_labels`,
`audit_find_missing_decoupling`, `audit_find_mpn_inconsistencies`,
`audit_find_placeholder_values`, `audit_find_missing_datasheets`.
ERC limpo é necessário, não suficiente: revisar função bloco a bloco
(`checklists/dr1-schematic-components.md`).

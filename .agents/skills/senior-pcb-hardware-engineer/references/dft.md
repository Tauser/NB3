# DFT — Design for Test (DR3, DR5)

Planejar testes desde o placement.

## Pontos de teste (mínimo recomendado)

GND (vários, perto de cada região), cada trilho de alimentação, reset,
enables, programação/debug (UART, JTAG/SWD, USB), interfaces de comunicação
(I2C, SPI CS/CLK, I2S), sinais críticos (PG, fault, interrupção), estados de
proteção.

## Diretrizes

- Acesso físico: ponta de multímetro/osciloscópio (pad ≥1,0 mm, espaçamento de
  GND próximo para ponta curta), analisador lógico (header ou pads em linha),
  fixture (pads ≥0,9 mm em grade, numa face, longe de componentes altos —
  confirmar com quem fará o fixture).
- **Não** criar stub em sinal crítico (USB, RF, clocks rápidos, MIPI) só para TP;
  usar o pad do componente ou um TP em linha sem ramo.
- Isolamento de blocos: resistores 0 Ω / jumpers de solda entre fonte e carga
  para bring-up por partes; medir corrente por trilho (shunt opcional, DNP).
- Diagnóstico: LED de alimentação/estado, UART de log acessível, modo de boot
  acessível sem desmontar.

Ferramentas: `pcb_add_testpoints_for_net_class`. Cobertura medida em
`templates/dft-review.md` (redes alvo com TP / total de redes alvo).

## Bring-up

Procedimento em `templates/bring-up-plan.md`: inspeção visual → resistência
entre trilhos e GND → fonte com limite de corrente → trilhos em sequência →
programação → interfaces → funções.

# Signal integrity (DR4)

## Classificar antes de rotear

Para cada interface: frequência, **tempo de subida** real do driver,
topologia (ponto a ponto, multidrop, barramento), requisitos do padrão. Uma
rede é "eletricamente longa" quando o atraso de ida é maior que ~1/6 do tempo de
subida (regra prática) — aí impedância e terminação importam
(`pcb_calc_termination`, `pcb_calc_wavelength`).

## Verificar

Impedância; reflexões e terminação (série no driver para ponto a ponto);
crosstalk (espaçamento ≥ 2–3× a altura ao plano para agressores rápidos — regra
prática a confirmar por simulação quando crítico); stubs; vias e mudanças de
referência (via de retorno ao lado); comprimento; pares diferenciais
(simetria, acoplamento constante, mesma camada, mesmo número de vias);
descontinuidades (fendas no plano sob a trilha são proibidas); acoplamento com
switch nodes e clocks.

## Regras por interface (consultar o padrão/datasheet; não usar regra universal)

| Interface | Pontos principais |
|---|---|
| USB 2.0 FS/HS | par 90 Ω diferencial, comprimento curto, ESD de baixa capacitância junto ao conector, sem stubs para TP |
| I2C | pull-ups dimensionados pela capacitância do barramento e velocidade; comprimento total; não é crítico em impedância |
| SPI rápido / QSPI (flash, PSRAM) | ponto a ponto curto, terminação série no clock se longo, casamento só quando o datasheet do MCU especifica |
| I2S / PDM | clocks (BCLK/MCLK) longe de analógico; retorno contínuo |
| Interfaces paralelas de LCD (RGB/8080) e MIPI DSI/CSI | MIPI: pares 100 Ω, casamento intra/inter-par conforme especificação; paralelo: agrupar, comprimento curto |
| Cristais | trilhas curtíssimas, guarda de GND, nada passando por baixo |
| RF (2,4 GHz) | 50 Ω coplanar com GND, vias de costura, rede de casamento junto ao pino, keepout de antena |

## Evidência

Cálculo (`CALC`) e inspeção (`INSP`) por padrão; simulação SI (`SIM`) quando a
margem for incerta; medição de olho/forma de onda (`MEAS`) no EVT/DVT. Não
inventar resultado de simulação.

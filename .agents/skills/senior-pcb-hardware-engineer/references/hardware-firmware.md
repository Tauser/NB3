# Integração hardware ↔ firmware (DR0, DR1)

Não modificar pinagem existente sem analisar o impacto no firmware e registrar
(ECO com impacto de firmware).

## Verificar

GPIOs e multiplexação de pinos (matriz de periféricos do MCU); pinos reservados
(flash/PSRAM internos, USB, JTAG); **pinos de strapping** e seu estado elétrico
durante o boot (nenhuma carga externa pode forçar um strap errado); estado dos
pinos no reset (alta impedância? pull interno?) e o efeito disso nas cargas
(MOSFET de motor, enable de amplificador); pull-ups/downs; níveis lógicos e
domínios de tensão (ex.: bancos de I/O em 1,8 V); endereços I2C únicos;
chip selects; interrupções (linha compartilhada? open-drain?); DMA e
periféricos usados simultaneamente; reset e watchdog externos; programação e
debug (UART/USB/JTAG acessíveis, modo de download); recuperação (forçar
bootloader sem desmontar); sleep (correntes de fuga por pull, periféricos
alimentados); sequenciamento; atualização de firmware (OTA, partição, energia
durante gravação).

## Artefatos

| Artefato | Conteúdo |
|---|---|
| Pin map | pino físico, GPIO, função, rede, direção, nível, pull, estado no boot, observação |
| Interface map | barramento, dispositivos, endereço/CS, velocidade, conector |
| Hardware configuration | constantes que o firmware precisa (um único arquivo de configuração de placa no firmware) |
| Boot requirements | straps, tempos, sequência |
| Power sequence | ordem, tempos, PG |
| Programação | interface, conector, procedimento, porta |

A fonte da verdade da pinagem é **uma** (esquemático), e o arquivo de
configuração de placa do firmware é derivado dela e conferido a cada revisão
(`scripts/compare_netlists.py` ajuda a detectar redes renomeadas/movidas).

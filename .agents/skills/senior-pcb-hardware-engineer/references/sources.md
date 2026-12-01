# Registro de fontes técnicas

Toda fonte que embase um número, regra ou decisão entra aqui (ou no registro do
projeto). Campos: fabricante, documento, URL oficial, revisão, data de consulta,
requisito extraído, aplicabilidade, limitações. **Status**: `CONSULTADO` (lido na
data indicada) ou `A CONSULTAR` (identificado, ainda não lido; não pode embasar
número).

## Capacidades de fabricação (consultadas)

| Fabricante | Documento | URL | Revisão | Consulta | Extraído | Limitações |
|---|---|---|---|---|---|---|
| JLCPCB | PCB Capabilities | https://jlcpcb.com/capabilities/pcb-capabilities | página web, sem número | 2026-12-01 | valores em `profiles/jlcpcb.json` | FAQ da página diverge na faixa de espessura (0,4–3,2 vs 0,4–4,5 mm); nome do stackup padrão 4L não listado na página |
| PCBWay | PCB Capabilities | https://www.pcbway.com/capabilities.html | página web | 2026-12-01 | valores em `profiles/pcbway.json` | tabela "advanced" diverge da "standard" em tamanho máximo |
| Eurocircuits | PCB design guidelines – classification | https://www.eurocircuits.com/pcb-design-guidelines-classification/ | tabela 5-2024 V3 (imagem) | 2026-12-01 | só regras textuais (códigos de classe, IPI=IAR+0,075 mm ≥0,200 mm, anel NPTH conectado 0,30 mm recomendado) | tabela de valores é imagem não lida: limites numéricos `null` no perfil |
| eda-agent | catálogo de fabricantes embarcado (`design_list_fab_vendors`) | MCP local | eda-agent 0.8.3 | 2026-12-01 | lista de 15 fabricantes com URL e data de coleta (JLCPCB 2026-10-22, 36 stackups) | dados coletados pelo eda-agent, não por este harness |

## Normas

| Entidade | Documento | Status | Observação |
|---|---|---|---|
| IPC | ver [industrial-standards.md](industrial-standards.md) | A CONSULTAR | revisões não verificadas (shop.ipc.org 403 em 2026-12-01) |

## Documentação de fabricantes de componentes (a consultar por projeto)

Exemplos de fontes primárias a usar; registrar revisão e data quando lidas.

| Fabricante | Documento | URL | Status |
|---|---|---|---|
| Espressif | ESP Hardware Design Guidelines (por chip) | https://docs.espressif.com/projects/esp-hardware-design-guidelines/ | A CONSULTAR |
| Espressif | Datasheets e Technical Reference Manuals | https://www.espressif.com/en/support/documents/technical-documents | A CONSULTAR |
| Texas Instruments | Datasheet do regulador (seção "Layout" / "Layout Example") | https://www.ti.com | A CONSULTAR |
| Analog Devices | Datasheet + avaliação (EVAL board user guide) | https://www.analog.com | A CONSULTAR |
| STMicroelectronics | AN de projeto de hardware da família do MCU | https://www.st.com | A CONSULTAR |
| Nordic Semiconductor | Reference layouts / hardware design | https://www.nordicsemi.com | A CONSULTAR |
| Raspberry Pi | "Hardware design with RP2040/RP2350" | https://www.raspberrypi.com/documentation/ | A CONSULTAR |

Regra prática: o **datasheet do CI** (seção de layout e exemplo de layout) e a
**placa de avaliação do fabricante** são a referência primária para posicionamento
de conversores, cristais, RF e desacoplamento. Copie a topologia e as
distâncias críticas, não o layout inteiro.

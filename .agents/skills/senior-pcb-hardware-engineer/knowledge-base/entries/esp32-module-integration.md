# Integração de módulo/SoC ESP32 (checklist de projeto)

| Campo | Valor |
|---|---|
| Categoria | microcontroladores / RF |
| Maturidade | **Referência documental** (pontos a confirmar no guia do chip específico) |
| Fonte | Espressif — ESP Hardware Design Guidelines, https://docs.espressif.com/projects/esp-hardware-design-guidelines/ (status: A CONSULTAR por chip/revisão) |
| Versão da entrada | 1 (2026-12-01) |

## Requisitos atendidos
Alimentação estável na partida e no pico do rádio, boot confiável, programação e
recuperação acessíveis, RF sem degradação pelo layout.

## Pontos a verificar no guia do chip usado
- Pinos de strapping e seus níveis exigidos no reset; nenhuma carga externa
  forçando nível errado.
- Pinos reservados para flash/PSRAM internos (variantes com PSRAM octal usam
  GPIOs adicionais) e domínio de tensão desses pinos.
- Circuito de EN/reset (RC recomendado) e acesso ao modo de download.
- Desacoplamento e bulk na alimentação do módulo para os picos de TX.
- Keepout de antena do módulo (cobre em todas as camadas e componentes) e posição
  do módulo na borda da placa.
- USB nativo (D+/D−) como par diferencial curto com ESD de baixa capacitância.

## Limitações
Entrada genérica; não substitui o guia do chip/módulo específico nem o
datasheet. Nenhum valor numérico é dado aqui de propósito.

## Evidências
Nenhuma medição associada.

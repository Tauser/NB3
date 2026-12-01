# Worst Case Circuit Analysis (DR1)

Não limitar a análise ao nominal. Template: `templates/worst-case-analysis.md`.

## Variáveis

Tensão de entrada mín/máx (incluindo queda em cabo e conector); temperatura
mín/máx; tolerâncias (resistores, referência de tensão, capacitância efetiva);
envelhecimento (deriva de resistores, perda de capacitância em eletrolíticos);
corrente e carga mín/máx; transientes; parâmetros críticos de componentes
(VIL/VIH, Vth de MOSFET, Iq, ganho, offset).

## Métodos

1. **Extreme Value Analysis (EVA)**: todos os parâmetros nos extremos que
   pioram a saída. Conservador e simples — padrão do harness.
2. **RSS**: soma quadrática quando as variáveis são independentes e há
   distribuição conhecida.
3. **Monte Carlo** (simulação): quando EVA reprova por pouco e há modelo.

## Casos típicos

Divisor de feedback de regulador (Vout com tolerância de Vref e resistores);
limiar de UVLO/brownout; níveis lógicos entre domínios (VOH mínimo vs VIH
máximo); pull-up de I2C (tempo de subida com C máxima, corrente de sink máxima);
corrente de LED; dissipação de LDO em Vin máximo; partida de motor em Vbat
mínimo; ganho de microfone/ADC no extremo.

Registrar fórmula, valores, resultado, margem e classe (`CALC`/`SIM`).

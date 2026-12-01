# Derating por categoria

Não existe porcentagem universal. Cada margem abaixo é **meta interna inicial**
do harness, ajustável por projeto, e deve ser justificada com a condição real
(tensão aplicada, temperatura, perfil de carga) e o datasheet do componente.
Quando o fabricante publica curva de derating, ela prevalece.

## Capacitores

| Tipo | Verificar | Meta interna inicial |
|---|---|---|
| MLCC classe II (X5R/X7R) | **capacitância efetiva com DC bias** (curva do fabricante, ex.: SimSurfing/K-SIM), temperatura, envelhecimento, tolerância | tensão nominal ≥ 1,5–2× a aplicada; projetar com a capacitância efetiva, não a nominal |
| MLCC C0G/NP0 | tolerância, temperatura | tensão nominal ≥ aplicada + transiente |
| Eletrolítico alumínio | vida a temperatura (regra de Arrhenius do fabricante), ripple RMS, ESR | tensão ≥ 1,25× aplicada; ripple ≤ especificado na temperatura real |
| Polímero / tântalo | surto na partida, ESR, inrush | tântalo MnO2: tensão ≥ 2× aplicada em barramentos de baixa impedância; polímero conforme fabricante |

## Resistores

Potência dissipada real ≤ 50–60 % da nominal na temperatura de operação (aplicar
a curva de derating térmico do datasheet); tensão de trabalho máxima do
encapsulamento (divisores em tensão alta); capacidade de pulso para inrush,
snubber, shunt; tolerância e TCR para referências e medição.

## MOSFETs

RDS(on) **na VGS real** de acionamento e em Tj quente (não o valor de 10 V se o
gate é 3,3 V); VDS ≥ 1,25–1,5× pico incluindo spikes indutivos; VGS com margem
ao absoluto; SOA para eventos lineares (hot-swap, inrush); Tj estimada ≤ 80 % de
Tj,max no pior caso; carga de gate vs driver; perdas de condução e chaveamento.

## Indutores

Corrente de pico < Isat (definição do fabricante: queda de 10/20/30 %) com
margem; corrente RMS < Irms (elevação térmica); DCR nas perdas; perdas no núcleo
na frequência real; blindado vs não blindado perto de sinais sensíveis.

## Reguladores e conversores

Limite de corrente vs pico real; dropout no pior caso (Vin mínimo, carga máxima,
temperatura); dissipação de LDO = (Vin−Vout)·Iout + Vin·Iq; estabilidade com o
capacitor real (ESR, capacitância efetiva); resposta a transiente; proteções
(UVLO, OCP, térmica); corrente quiescente para sleep.

## Conectores

Corrente por contato com derating térmico do fabricante para o número de vias
energizadas simultaneamente; tensão; retenção mecânica (trava); polarização;
ciclos de conexão; passo e bitola do cabo compatível; orientação.

## Registro

Cada componente crítico tem uma linha em `templates/component-selection.md`
com: condição real, limite do datasheet, margem obtida, meta, fonte e classe da
evidência.

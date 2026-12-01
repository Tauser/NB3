# Simulação

## Descobrir antes de prometer

`design_simulators` (MCP) informa o que está instalado. Em 2026-12-01: ngspice
só como DLL do KiCad (sem batch), LTspice e openEMS ausentes. Instalar
simulador exige autorização do usuário.

## Ferramentas candidatas

SPICE (ngspice, LTspice, simulador do Altium via `sim_*` quando o Altium está
aberto e os modelos estão anexados), calculadoras de impedância
(`pcb_calc_impedance`, Layer Stack Manager), PDN (`pcb_calc_pdn_target_impedance`),
térmica (`pcb_calc_thermal_vias`; simulador térmico se existir), SI (`pcb_calc_termination`,
simulação de linha em SPICE), estabilidade de malha (`design_simulate_loops`).

## Análises quando aplicável

Transiente (partida, load step), estabilidade (margem de fase), Monte Carlo
(tolerâncias), resposta em frequência (filtros, áudio), térmica, distribuição de
corrente, SI, impedância.

## Honestidade

Nunca inventar resultado. Rotular: cálculo analítico (`CALC`), simulação (`SIM`,
com ferramenta, versão, modelo e arquivo), inspeção (`INSP`), medição (`MEAS`),
pendente (`PEND`). Simulação com modelo genérico é registrada como tal.

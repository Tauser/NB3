# Workflow: prototype-bring-up (EVT)

**Entradas**: placa física; `templates/bring-up-plan.md` preenchido; mapa de
diagnóstico; firmware de teste.
**Pré-condições**: fonte de bancada com limite de corrente; multímetro;
osciloscópio quando houver; o usuário executa ou supervisiona as medições — o
agente não declara medição que não recebeu.
**Ferramentas**: procedimento; ferramentas de gravação do firmware do projeto
(respeitando as regras de porta/flash do projeto).

## Sequência

1. Inspeção visual (orientação de polarizados, pontes, componentes faltando).
2. Resistência de cada trilho para GND (sem alimentação), comparar com esperado.
3. Energizar com limite de corrente baixo; subir por estágios; medir trilhos.
4. Sequenciamento, reset, clock.
5. Programação; log serial.
6. Interfaces, uma a uma; depois funções.
7. Temperaturas iniciais; consumo por modo.
8. Registrar cada resultado (`MEAS`) em `templates/evt.md`; desvios viram
   problemas P0–P4 e, se necessário, `failure-analysis`.

**Evidências**: tabela de medições (`MEAS`) do EVT, fotos, logs seriais, capturas.
**Aceite**: todos os itens do EVT com medição registrada e dentro do critério.
**Bloqueadores**: corrente acima do esperado na energização → desligar, analisar.
**Recuperação**: isolar blocos (0 Ω/jumpers) conforme DFT.

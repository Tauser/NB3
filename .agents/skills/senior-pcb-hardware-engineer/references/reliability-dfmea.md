# Confiabilidade — DFMEA (DR1)

Template: `templates/dfmea.md`.

## Campos por modo de falha

Item/função · modo de falha · causa · efeito (local e no produto) ·
**Severidade (S 1–10)** · **Ocorrência (O 1–10)** só quando houver base
(dados de campo, taxa de falha do fabricante); caso contrário "N/D" ·
**Detecção (D 1–10)** · controle existente · mitigação · evidência (classe) ·
risco residual · responsável.

Use a **Severidade como prioridade principal** (S ≥ 9 exige mitigação de
projeto independentemente de O e D). RPN = S·O·D é só ordenação auxiliar quando
O é justificável; não usar RPN para dispensar uma severidade alta.

## Lista mínima a avaliar

Curto em trilhos e saídas; alimentação invertida; sobretensão; sobrecorrente;
brownout; periférico desconectado (sensor, tela, cabo); GPIO flutuante na
partida; travamento (firmware, barramento I2C preso); falha de comunicação;
sobreaquecimento; backfeeding; ESD em interfaces expostas; conector inserido
errado/invertido; componente fora de tolerância; perda parcial de alimentação
(um trilho cai, outro não); atuador travado (stall) quando houver motores.

## Saída

Tabela priorizada; cada S ≥ 8 com mitigação ou aceite explícito do Lead e do
usuário. Itens que dependem de teste viram casos no plano EVT/DVT.

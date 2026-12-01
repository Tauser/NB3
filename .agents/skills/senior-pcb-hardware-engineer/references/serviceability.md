# Design for Serviceability (DR5)

Facilitar identificação de falha, acesso, medição, substituição, solda,
retrabalho, desmontagem, reconexão e diagnóstico.

## Diretrizes

- Designators legíveis e próximos; blocos funcionais identificáveis na
  serigrafia.
- Conectores acessíveis com a carcaça aberta; cabos com polarização e trava
  para impedir conexão invertida; conectores iguais em funções diferentes →
  chaveamento mecânico, cores ou passos diferentes.
- Componentes de desgaste ou alto risco (fusível, conector, TVS, MOSFET de
  potência) em encapsulamentos retrabalháveis e acessíveis.
- Proteção contra erros de manutenção: polaridade invertida, conector no lugar
  errado, curto acidental de pontas em pads adjacentes de tensões altas.

## Mapa de manutenção (`templates/bring-up-plan.md`, seção "mapa de diagnóstico")

Para cada trilho: tensão esperada e tolerância, ponto de medição (TP), corrente
em repouso esperada. Sequência de inicialização (quem liga quem, PG, reset).
Sinais relevantes (clock, reset, UART log). Tabela sintoma → causas prováveis →
procedimento seguro de diagnóstico (sempre com fonte limitada em corrente antes
de energizar placa suspeita).

# Validação do produto — EVT, DVT, PVT

Validação CAD não é validação de produto. Nenhum desses estágios é declarado
aprovado sem evidência de hardware físico (`MEAS`).

## EVT — Engineering Validation Test (`templates/evt.md`)

Protótipo funciona como projetado? Inspeção visual e de montagem; continuidade
e ausência de curto entre trilhos; energização com fonte limitada em corrente;
sequenciamento; tensões e ripple; consumo por modo; programação; comunicação e
interfaces; funcionalidade; temperatura inicial dos pontos quentes; proteções
(polaridade, sobrecorrente) quando seguro testar.

## DVT — Design Validation Test (`templates/dvt.md`)

O projeto atende os requisitos em toda a faixa? Desempenho; temperatura
(ambiente mín/máx, dentro da carcaça); variação de alimentação; transientes;
confiabilidade e ciclos de operação; integração mecânica (montagem, quedas,
conectores); ESD (pré-teste e laboratório); EMC (pré-scan e ensaio); condições
ambientais; falhas previsíveis do DFMEA. Selecionar ensaios pelos requisitos do
produto.

## PVT — Production Validation Test (`templates/pvt.md`)

A produção repete? Consistência de fabricação e montagem; inspeção (AOI, raio-X
para BGA/QFN); teste de produção (fixture, tempo, cobertura); programação em
linha; rendimento; repetibilidade; rastreabilidade (lote, serial); procedimento
de reparo; controle de qualidade.

Cada caso de teste: requisito ligado, procedimento, critério de aceite,
equipamento, resultado, evidência (foto, captura, planilha), responsável.

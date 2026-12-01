# Normas industriais — aplicabilidade e limites de uso

## Regra de uso

- O texto integral das normas IPC é pago e **não está disponível** neste
  harness. Cite uma norma só pelo **escopo** (o que ela cobre). Requisito
  numérico atribuído a uma norma precisa de fonte consultada registrada em
  [sources.md](sources.md); sem isso, use os limites do fabricante (perfil) e
  metas internas, chamando-os pelo nome certo.
- **Revisão vigente**: verificar em electronics.org (IPC) na data de uso. A
  consulta automática de 2026-12-01 falhou (shop.ipc.org 403; ipc.org redireciona
  para electronics.org). A coluna "Revisão" abaixo é `A VERIFICAR` até alguém
  registrar a consulta.
- Nunca escrever "conforme IPC-xxxx", "Classe 2 atendida", "certificado" ou
  colocar marca regulatória sem evidência documental (relatório de fabricante,
  ensaio, certificado).

## Escopo das normas

| Norma | Escopo | Uso no harness | Revisão |
|---|---|---|---|
| IPC-2221 | Requisitos genéricos de projeto de placa impressa (espaçamento elétrico, condutores, furos, materiais) | Base de projeto; fórmula de capacidade de corrente legada (ver nota) | A VERIFICAR |
| IPC-2222 | Seccional de 2221 para placas rígidas orgânicas | Complementa 2221 para FR-4 | A VERIFICAR |
| IPC-2152 | Capacidade de corrente de condutores (curvas por medição) | Dimensionamento de trilhas de potência; substitui as curvas legadas de 2221 | A VERIFICAR |
| IPC-7351 | Land patterns SMD (níveis de densidade A/B/C, nomenclatura) | Validação de footprints | A VERIFICAR |
| IPC-7352 | Land patterns (sucessora/complemento de 7351, inclui THT) | Validação de footprints | A VERIFICAR |
| IPC-6012 | Qualificação e desempenho de placas rígidas (Classes 1/2/3) | Especificar classe na nota de fabricação | A VERIFICAR |
| IPC-A-600 | Aceitabilidade de placas nuas | Inspeção de recebimento | A VERIFICAR |
| IPC-A-610 | Aceitabilidade de montagens eletrônicas | Critério de inspeção da montagem | A VERIFICAR |
| J-STD-001 | Requisitos de processo de soldagem | Processo do montador | A VERIFICAR |
| IPC-2581 | Formato aberto de dados de fabricação/montagem | Pacote de liberação alternativo a Gerber | A VERIFICAR |

**Nota IPC-2221 (corrente):** a relação `I = k·ΔT^0.44·A^0.725` (k=0,048
externa, 0,024 interna; A em mil²) é a fórmula legada amplamente publicada,
implementada em `scripts/hwlib/calc.py` e no `pcb_calc_track_current_capacity`
do MCP (conferidos entre si: 20 mil, 1 oz, externa, ΔT 10 °C → 1,46 A). Ela é
conservadora para trilhas internas em alguns casos e otimista em outros; para
correntes relevantes use IPC-2152 (curvas) ou medição, e registre a classe da
evidência como `CALC (IPC-2221 legado)`.

## Classe IPC

Ponto de partida para eletrônicos convencionais: **Classe 2** (serviço
dedicado). Classe 3 só quando o produto exige alta confiabilidade e o
fabricante a oferece (custo, anel anular e inspeção maiores). Registre a classe
escolhida como requisito em DR0 e na nota de fabricação em DR6.

## Normas de produto (identificar em DR0)

Segurança elétrica (ex.: família IEC 62368-1 para equipamentos de áudio/TI),
EMC (ex.: CISPR 32/35, FCC Parte 15, ANATEL no Brasil), rádio (módulos
certificados e condições de uso do certificado), baterias (ex.: IEC 62133),
brinquedos quando aplicável. O harness **identifica** a aplicabilidade e a
deixa como requisito `PENDENTE` com responsável; não interpreta texto normativo
não consultado.

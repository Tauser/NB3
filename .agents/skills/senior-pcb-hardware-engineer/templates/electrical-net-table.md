# Tabela elétrica de redes (entrada do plano de roteamento)

Preencha antes de rotear. Valor desconhecido = `PENDENTE`, nunca estimado em
silêncio. Estrutura adaptada de AI-PCB-layout (CC BY 4.0; ver
`THIRD_PARTY_NOTICES.md`).

## Nós (tensão)

| Rede | V pico | dv/dt | Classe (potência/chaveado/sinal/sensível) | Fonte |
|---|---|---|---|---|

## Ramos (corrente)

| Caminho (de → para) | I RMS | I pico / falha | di/dt | Orçamento parasita (mΩ, nH) | Fonte |
|---|---|---|---|---|---|

## Redes sensíveis

| Rede | Limiar / margem de ruído | Agressores prováveis | Distância mínima / blindagem | Fonte |
|---|---|---|---|---|

## Plano por blocos

| Bloco | Redes | Modo (A agente / B revisor roteia, agente verifica / C híbrido) | Corredor reservado | Gate do bloco |
|---|---|---|---|---|

Ordem: plano de terra e de alimentação primeiro; laços quentes; sensíveis;
o resto. Cada bloco fecha com o laço de
`workflows/layout-iteration-loop.md` e o relatório do passo:
**aprovar / aprovar com mudanças / refazer / parar**.

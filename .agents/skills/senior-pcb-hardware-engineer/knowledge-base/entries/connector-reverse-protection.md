# Proteção de entrada contra inversão e conexão errada

| Campo | Valor |
|---|---|
| Categoria | proteções |
| Maturidade | **Referência documental** |
| Fonte | prática difundida em notas de aplicação de fabricantes de MOSFETs e controladores ideal-diode (TI, Analog Devices, Nexperia) — documentos específicos A CONSULTAR ao aplicar |
| Versão da entrada | 1 (2026-12-01) |

## Opções e trade-offs
| Solução | Queda / perda | Observação |
|---|---|---|
| Diodo série (Schottky) | ~VF × I | simples; perda relevante acima de ~0,5 A |
| MOSFET P no lado alto (gate ao GND via resistor, zener gate-source) | I² × RDS(on) | barato; checar VGS máx com a tensão de entrada e RDS(on) na VGS real |
| Controlador ideal-diode + N-MOSFET | mínima | também bloqueia backfeed; custo maior |
| Fusível/PTC + TVS | — | complementa: proteção de sobrecorrente e surto |

## Layout recomendado
Proteção junto ao conector; TVS com retorno curto ao GND; trilhas de potência
dimensionadas pelo caminho completo.

## Limitações
Sem cálculo para um caso específico; aplicar com o derating de MOSFET
(`references/component-derating.md`) e WCCA.

## Evidências
Nenhuma medição associada.

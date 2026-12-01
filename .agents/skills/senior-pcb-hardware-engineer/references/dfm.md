# DFM — Design for Manufacturing (DR2, DR5)

## Perfis

Cada fabricante tem um perfil JSON em `profiles/` com **dois blocos
separados**: `fab_limits` (capacidade mínima publicada pelo fabricante, com
fonte e data) e `design_targets` (metas internas conservadoras). As regras do
CAD usam `design_targets`. Limite do fabricante só entra como **exceção local
justificada** (lista `exceptions` do projeto), nunca como regra global.

`scripts/validate_manufacturing.py` confere Gerber/drill exportados contra o
perfil e informa separadamente "viola o fabricante" (P1) e "abaixo da meta
interna" (P2/P3 conforme o caso).

## Itens

Número de camadas e stackup; espessura e tolerância; peso de cobre (largura e
espaçamento mínimos crescem com o cobre); material e Tg; largura mínima;
clearance; vias (furo, pad, anel); furos PTH/NPTH; aspect ratio
(espessura/furo); anel anular; copper-to-edge (fresado e V-cut diferem);
máscara (expansão, dam entre pads — depende da cor); via tenting; via-in-pad
(processo e custo); acabamento (HASL vs ENIG para fine-pitch/BGA); impedância
controlada; fresagem e slots; panelização (V-cut exige contorno reto e
espessura mínima; tab/mouse-bite); tolerâncias de contorno e furo.

## Princípios

- Não projetar sistematicamente no limite. Meta típica: ≥ 1,5× o mínimo do
  fabricante em largura/espaçamento quando o espaço permite.
- Não usar tecnologia especial (microvia, cega/enterrada, via-in-pad preenchida,
  cobre pesado, impedância apertada) quando a convencional atende.
- Conferir a regra de fabricação contra os **arquivos exportados**, não só o
  DRC do CAD.

Checklist: `checklists/dr5-silk-dfm-dfa-dft.md`.

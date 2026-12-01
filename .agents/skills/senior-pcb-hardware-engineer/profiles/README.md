# Perfis

Dois tipos, combináveis:

- **Fabricante** (`jlcpcb`, `pcbway`, `eurocircuits`, `industrial-default`):
  `fab_limits` = capacidade mínima **publicada** pelo fabricante (com fonte e
  data em `verified`), `design_targets` = metas internas conservadoras,
  `preferred`, `exceptions_policy`, `assembly`, `special_tech`.
- **Classe de projeto** (`prototyping`, `four-layer-embedded`,
  `two-layer-conventional`, `high-density`, `power-electronics`,
  `mixed-signal`, `rf-design`): só `design_targets` (sobrepõem as do
  fabricante) e `guidance`.

Regras:

1. As regras do CAD vêm de `design_targets` efetivas (fabricante + classe).
2. `fab_limits` nunca é regra global; só exceção local registrada.
3. Uma meta de classe **abaixo** do limite do fabricante é erro de configuração
   (`scripts/validate_manufacturing.py` e `scripts/validate_skill.py` detectam).
4. Valor `null` = não verificado; o script trata como "sem limite conhecido" e
   avisa. Nunca preencher de memória.
5. Reverificar o perfil do fabricante quando `verified.date` tiver mais de 180
   dias ou antes de um release.

Chaves de comprimento em mm:

| Chave | Significado |
|---|---|
| `min_track_mm` / `min_space_mm` | largura / espaçamento de cobre (1 oz) |
| `min_via_drill_mm` / `min_via_pad_mm` | furo e pad de via |
| `min_pth_drill_mm` / `min_npth_drill_mm` | furo metalizado / não metalizado |
| `min_annular_ring_mm` | anel anular |
| `hole_to_hole_mm` | parede a parede entre furos (via) |
| `copper_to_edge_routed_mm` / `copper_to_edge_vcut_mm` | cobre à borda |
| `min_mask_dam_mm` | ponte de máscara entre pads |
| `min_silk_line_mm` / `min_silk_height_mm` | serigrafia |

`fab_limits` pode ter `default` (1–2 camadas) e `multilayer` (sobrepõe para
≥4 camadas).

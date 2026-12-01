# DFA — Design for Assembly (DR5)

| Item | Diretriz |
|---|---|
| Face | montagem em uma face sempre que possível; dupla face só com análise de custo, perfil e peso dos componentes na face inferior |
| Orientação | polarizados na mesma orientação por região; facilita AOI e inspeção manual |
| Espaçamento | courtyards sem sobreposição; folga para bico de pick-and-place e retrabalho (BGA/QFN: anel livre de componentes altos) |
| Fiduciais | ≥3 globais não colineares (ou conforme montador), com abertura de máscara; locais para fine-pitch se o montador pedir |
| Stencil / pasta | redução em EP (janelas), pads grandes; DNP sem pasta (`pcb_apply_dnp_paste_exclusion`) |
| Tombstoning | pads simétricos, conexão térmica equilibrada nas duas pontas de passivos pequenos (thermal relief no lado do plano) |
| EP | vias tented/plugged ou em padrão que não drene solda |
| Thermal relief | em pads conectados a planos, salvo quando a corrente/térmica exige sólido (registrar) |
| PnP | origem e rotação conferidas; tabela de correção de rotação para o montador (ex.: JLC CPL) |
| MSL | componentes MSL ≥3 identificados (baking) |
| Altos/sombreamento | componentes altos não sombreiam pequenos no reflow; THT agrupados para solda seletiva/manual |
| Montador | regras do montador (JLCPCB/PCBWay assembly): tamanho mínimo de placa, bordas de transporte (rails), peças "basic/extended" |

Ferramentas: `proj_export_jlc_assembly` (BOM + CPL no formato JLC),
`scripts/analyze_placement.py` (rotações, faces, proximidade de borda),
`scripts/audit_bom.py` (DNP, MPN, consistência).

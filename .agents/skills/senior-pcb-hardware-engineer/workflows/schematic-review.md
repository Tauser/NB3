# Workflow: schematic-review (HARDWARE_REVIEW)

**Entradas**: projeto com esquemáticos; requisitos; datasheets dos CIs.
**Pré-condições**: projeto compila (`proj_compile`).
**Ferramentas**: `run_erc`, `proj_get_erc_violations`, `design_audit_schematic`,
`audit_*` de esquemático, `proj_get_connectivity_many`, `proj_get_bom`,
`sch_render_svg`; `scripts/compare_netlists.py` (contra revisão anterior);
`scripts/audit_bom.py`.

## Sequência

1. ERC e auditorias automáticas → lista bruta.
2. Revisão por bloco funcional (alimentação primeiro): cada CI contra o circuito
   de aplicação do datasheet (pinos, capacitores, resistores de configuração,
   pinos não usados, straps).
3. Cálculos: divisores, limites, dissipação, pull-ups, WCCA dos itens críticos.
4. Proteções e cenários de falha (DFMEA).
5. Integração com firmware: pin map ([hardware-firmware.md](../references/hardware-firmware.md)).
6. Componentes: MPN, ciclo de vida, padronização (BOM audit).
7. Legibilidade: nomes de rede, hierarquia, notas.
8. Relatório `templates/design-review.md` (gate DR1).

**Evidências**: relatório ERC, saídas das auditorias, cálculos, `audit_bom.py`, pin map.
**Aceite**: ERC sem erros não justificados; todo bloco revisado com estado;
P0/P1 abertos listados.
**Bloqueadores**: datasheet ausente de CI crítico.
**Recuperação**: somente leitura; correções viram ECO separada.

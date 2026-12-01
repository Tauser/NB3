# Workflow: existing-board-audit (AUDIT_ONLY)

**Entradas**: projeto (PrjPcb/PcbDoc/SchDoc ou KiCad) e/ou exportações (BOM,
PnP, netlist, Gerber/drill); perfil de fabricação; requisitos conhecidos.
**Pré-condições**: modo somente leitura confirmado — **nenhuma escrita** no CAD,
nem "pequenas correções".
**Ferramentas**: MCP readonly (`get_board_info`, `pcb_layout_audit`,
`pcb_get_board_statistics`, `pcb_get_unrouted_nets`, `review_design`,
`audit_*`, `run_drc`/`run_erc` — estes executam verificação mas não alteram o
projeto; não salvar), `pcb_render_png/svg/3d`; scripts do harness.

## Sequência

1. Inventário: documentos, variantes, revisão, stackup, regras, classes.
2. Baseline determinístico (salvar JSON em evidence/): `pcb_layout_audit
   (expect_file)`; captura do Altium com `capture_board.py`
   ([eda-agent-integration.md](../references/eda-agent-integration.md)) →
   `check_layout_rules.py`, `analyze_placement.py`, `analyze_routing.py`,
   `connectivity_report.py` (seis verdictos separados),
   `connectivity_snapshot.py --save`; `audit_bom.py`,
   `validate_manufacturing.py` (se houver Gerber), DRC/ERC.
3. Revisão por gate aplicável (checklists DR1–DR5), registrando cada item como
   Aprovado / ressalva / Bloqueado / Não verificado com evidência.
4. Controle visual: renders de cada camada e 3D.
5. Problemas classificados P0–P4 com local (designator/rede/coordenada),
   evidência e correção proposta (sem executar).
6. Quality score (`quality_score.py`) com cobertura.
7. Relatório `templates/layout-audit.md` + `templates/design-review.md`.

**Evidências**: JSON dos scripts e saídas do MCP em evidence/, renders, relatório de gate.
**Aceite**: todo item do checklist tem estado e evidência ou "Não verificado"
explícito; nenhuma alteração em arquivos do projeto (`git status` confirma).
**Bloqueadores**: Altium fechado e sem exportações → auditoria limitada ao que
houver; registrar a limitação.
**Recuperação**: n/a (somente leitura). Se algo foi alterado por engano,
`app_checkpoints` restore / descartar sem salvar.

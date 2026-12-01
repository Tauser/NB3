# Workflow: placement-redesign (PLACEMENT_OPTIMIZATION)

**Entradas**: PcbDoc aberto, requisitos mecânicos, lista de componentes fixos.
**Pré-condições**: autorização explícita para mover componentes; Preparação
segura (workflows/README.md); DR2 (regras) existente ou definido junto.
**Ferramentas**: `pcb_get_components`, `pcb_export_coordinates`,
`pcb_move_components`, `pcb_align_components`, `pcb_distribute_components`,
`pcb_check_placement_collision`, `pcb_plan_placement` (dry-run),
`pcb_layout_audit` (placement, loop, rotation), `pcb_create_room`,
`pcb_render_png`; `scripts/analyze_placement.py`, `check_layout_rules.py`
(BR-*, DC-*), `compare_layouts.py`, `connectivity_snapshot.py`.

## Sequência

1. Baseline: auditoria de placement ([floorplanning.md](../references/floorplanning.md)),
   captura neutra + `check_layout_rules.py` com as regras de bloco
   ([layout-rules.md](../references/layout-rules.md)), `pcb_layout_audit`,
   snapshot de conectividade, renders.
2. Floorplan por regiões; travar fixos (lista `locked` do `--pairs`).
3. Gerar 2–3 alternativas como JSON neutro (coordenadas planejadas,
   `pcb_plan_placement` em dry-run, rotações do `rotation_audit`).
4. Escolher com `compare_layouts.py baseline A B C --pairs` (tier 0 legal →
   tier 1 pares críticos → HPWL → grade; empate mantém o baseline) e justificar
   em `templates/placement-alternatives.md`.
5. Aplicar em lotes por bloco seguindo
   [layout-iteration-loop.md](layout-iteration-loop.md): colisão antes,
   checkpoint, `pcb_move_components`, releitura, medição.
6. Organização final: orientações, alinhamento por região, designators.
7. Métricas depois; comparação (`templates/before-after-comparison.md`).

**Evidências**: JSON antes/depois, renders, tabela de alternativas.
**Aceite**: nenhum componente fixo movido; zero colisões; métricas críticas
(desacoplamento, hot loops, redes críticas) iguais ou melhores; DRC de
placement limpo.
**Bloqueadores**: requisito mecânico desconhecido para um conector externo.
**Recuperação**: checkpoint restore; backup.

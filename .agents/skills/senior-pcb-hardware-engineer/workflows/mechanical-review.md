# Workflow: mechanical-review (HARDWARE_REVIEW / DR3)

**Entradas**: PCB com modelos 3D; modelo da carcaça (STEP) quando existir;
requisitos mecânicos.
**Pré-condições**: lista de componentes sem modelo 3D conhecida (limitação).
**Ferramentas**: `pcb_get_board_outline`, `proj_component_models`,
`pcb_check_placement_collision`, `pcb_render_3d`, `proj_export_step`,
`footprint_check_3d_model`; CAD mecânico do projeto (ex.: Fusion) só com
autorização do usuário para abrir/alterar.

## Sequência

1. Contorno, furos, cantos, keepouts vs requisitos/carcaça.
2. Modelos 3D presentes e conferidos (altura, alinhamento).
3. Clearances 3D entre componentes e com a carcaça.
4. Conectores externos: alinhamento, tolerância, esforço, cabo e raio de
   curvatura, acesso a travas FPC, cartões, botões, TPs.
5. Antena e áreas de exclusão.
6. Montagem/desmontagem e manutenção.
7. `templates/mechanical-review.md`.

**Evidências**: renders 3D, relatório de colisões, STEP exportado, lista de modelos ausentes.
**Aceite**: zero colisões com modelos verificados; limitações (modelos
ausentes, carcaça indefinida) listadas como `PEND`.
**Bloqueadores**: carcaça indefinida para interface externa.
**Recuperação**: somente leitura.

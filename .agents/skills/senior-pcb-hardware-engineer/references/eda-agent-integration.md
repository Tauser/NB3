# Integração com o EDA Agent (eda-agent 0.8.3)

O backend CAD é o MCP `altium` (eda-agent), já instalado. A skill **não o
substitui nem duplica**: as ferramentas nativas medem e escrevem; os scripts do
harness cobrem só o que elas não verificam. Nada de servidores MCP extras: o
eda-agent ocupa o slot de script do Altium, e um segundo servidor (ex.: o
`altium-mcp` do altium-claude-skills) disputaria esse slot.

Validado ao vivo em placa descartável em 01/12/2026 (Altium 26.12.2.9, script
2026.11.29.2). Matriz completa e armadilhas: [altium-automation.md](altium-automation.md).

## Quem faz o quê

| Necessidade | Nativo (eda-agent) | Harness (preenche lacuna) |
|---|---|---|
| Placement legal, colisão | `pcb_check_placement_collision`, `pcb_layout_audit`→placement | `compare_layouts.py` tier 0 |
| Plano de placement | `pcb_plan_placement` (dry-run por padrão) | `compare_layouts.py` decide se adota |
| Conectividade roteada | `pcb_layout_audit`→connectivity, `pcb_get_unrouted_nets` | — |
| Netlist preservada | — | `connectivity_snapshot.py` (hash + contratos), `compare_netlists.py` |
| DRC clearance | `pcb_layout_audit`→drc, `pcb_run_drc`, `pcb_smart_drc` | — |
| Largura de trilha × corrente | `pcb_calc` (`trace_width_for_current`) | `check_layout_rules.py` PW-001/002 (elo mais fraco, pescoços) |
| Laços de desacoplamento (nH) | `pcb_layout_audit`→loop_audit, `design_find_loops` | DC-001/002/003 (distância, órfão, via de GND) |
| Regras de bloco near/apart | — | BR-* em `check_layout_rules.py` |
| Ruidoso × sensível | — | NS-001 |
| Desvio de rota | `pcb_tidy_tracks` (dry_run mostra o ganho) | DT-001 (roteado/MST) |
| Vias: retorno, pad, térmico | `audit_find_signal_vias_without_return`, `pcb_calc_thermal_vias` | VP-001, VG-001, TP-001 |
| Keep-out de conector/antena | regras do Altium | KO-001 (retângulo declarado) |
| Cantos, escadas, entrada de pad | `pcb_layout_audit`→corner/track_shape/pad_entry | — |
| Rotação que encurta redes | `pcb_layout_audit`→rotation_audit | — |
| Comparar alternativas | — | `compare_layouts.py` (lexicográfico) |
| Visual | `pcb_render_svg`, `pcb_render_png`, `pcb_render_3d` | — |
| Roteamento planejado | `pcb_route_brief` → `pcb_route_round` → `pcb_route_review` → `pcb_route_simulate` | — |
| Serigrafia | `pcb_resize_designators`, `pcb_autoplace_silkscreen`, audits de texto | — |
| Gerber/fab | `proj_generate_fab_package`, `pcb_get_fab_stats` | `validate_manufacturing.py`, `validate_release.py` |

## Captura (placa → JSON neutro)

Uma chamada grava a placa inteira (`pcb_save_board_text`), então a captura é
um instante só, com unidade em cada valor, sem paginação e com pads soltos,
travas e o cobre derramado dos polígonos (com furos). É o caminho padrão; o
bundle de respostas (`altium_to_neutral.py`) fica para placas sem a ferramenta.

1. Portão de identidade ([layout-iteration-loop.md](../workflows/layout-iteration-loop.md)):
   placa em foco (`app_get_active_document`), `app_edited_documents`.
2. Sem nenhuma escrita no meio: `pcb_save_board_text(path=dump.json,
   format="json")`; `pcb_get_board_statistics` (contador independente);
   `rows_read(doc="pcb", kind="pad", fields="owner,name,x,y,testpoint_top,
   testpoint_bottom", limit=5000)` para pontos de teste; `app_edited_documents`.
3. `python scripts/capture_board.py build dump.json --board PLACA.PcbDoc
   --stats stats.json --edited edited.json [--pad-rows rows.json] -o board.json`.
   Falha (saída 1 ou 2) se a contagem do dump não bate com a do Altium, se o
   dump é de outra placa, se falta membro de rede ou se um comprimento vem
   sem unidade. Grava o hash do arquivo e se havia edição não salva.
4. Antes de reusar a captura: `capture_board.py fresh board.json` (hash mudou =
   velha). Na auditoria final: nova captura do zero e `capture_board.py compare
   usada.json nova.json`.

Leitura grande vai para `tool-results/`; use essa resposta como arquivo. O
estado antes/depois de uma mudança ou restore se compara com
`compare_board_state.py` (dump contra dump, mais as regras).

## Laço de iteração (toda escrita)

Detalhe em [../workflows/layout-iteration-loop.md](../workflows/layout-iteration-loop.md).

`capturar → medir (nativo + harness) → planejar/dry-run → comparar →
checkpoint → aplicar em lote → reler → medir de novo → aceitar ou desfazer`

**Critério de aceite de cada passo: nenhuma verificação piora.** Um script
melhorar enquanto o `pcb_layout_audit` piora é regressão. Na validação,
alargar VIN para 40 mil zerou o PW-001, mas o DRC subiu de 19 para 26 e
apareceram 2 `wider_than_pad` (trilha de 40 mil em pad de 9,4 mil). A correção
certa foi estreitar a entrada do pad (≤ 1 mm a 8 mil); o PW-002 registra o
estreitamento sem reprovar o caminho.

## Prioridades → ferramentas

| Prioridade | Medir | Corrigir |
|---|---|---|
| Floorplan / placement | `pcb_layout_audit` (placement, rotation, loop), `analyze_placement.py`, `compare_layouts.py` | `pcb_move_components` (lotes), `pcb_plan_placement` → gate → aplicar |
| Roteamento por rede | `pcb_route_review`, `pcb_get_trace_lengths`, DT-001 | `pcb_place_tracks`/`pcb_place_vias`, `pcb_route_round`, `pcb_unroute` por rede |
| Refino geométrico | corner/track_shape/pad_entry | `pcb_tidy_tracks` (dry_run antes), `pcb_cleanup_tracks`, `pcb_gloss` |
| Fanout/escape | pad_entry, VP-001, VG-001 | trilhas curtas no eixo do pad; via fora do pad salvo EP |
| Potência | PW-001/002, `pcb_calc`, loop_audit | `pcb_set_track_width` **só no corpo**; pescoço na entrada de pad fino |
| Retorno / SI | return_via_audit, NS-001, plane_region | `pcb_place_vias` de retorno ≤ 40 mil; `pcb_place_stitching_vias` |
| Térmica | TP-001, `pcb_calc_thermal_vias` | vias no EP pela recomendação do datasheet |
| Serigrafia | audits de texto, render | `pcb_resize_designators`, `pcb_autoplace_silkscreen` |
| DFM/DFA/DFT | `pcb_get_fab_stats`, `validate_manufacturing.py`, `audit_bom.py` | ECO ou MANUAL_ROUTING |

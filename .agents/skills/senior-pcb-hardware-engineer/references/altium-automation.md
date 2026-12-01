# Automação real do Altium — matriz de capacidades

## Ambiente descoberto (2026-12-01)

| Item | Valor | Como foi verificado |
|---|---|---|
| Interface | MCP `altium` = **eda-agent 0.8.3** (`hardware/eda-agent`, venv `hardware/eda-agent-venv`) | `app_ping` |
| Ponte com o Altium | script DelphiScript `hardware/eda-agent/scripts/altium/Main.pas` (2026.11.29.2) rodando dentro do Altium via `StartMCPServer` em `Altium_API.PrjScr` | `app_ping`: `version_match: true` |
| Versão do Altium | **26.12.2.9** | `app_ping.altium_version` (01/12/2026) |
| Ferramentas | 732 (snapshot em [data/altium-tool-catalog.json](data/altium-tool-catalog.json)) | `tool_catalog` |
| Maturidade | 82 `offline` (sem Altium), 87 `simulator`, 563 `live_only` | catálogo |
| Interação | 607 readonly/silent sem diálogo; 11 `modal` (abrem diálogo bloqueante); 2 `partial` | catálogo |
| Simuladores | ngspice: só a DLL do KiCad (batch indisponível); LTspice e openEMS ausentes | `design_simulators` |
| KiCad | backend do eda-agent existe; KiCad 9 instalado (`C:/Program Files/KiCad/9.0`) | `design_simulators` (caminho da DLL) |

Regra do servidor: ferramentas agrupadas pelo **documento** em que agem —
`lib_` (.PcbLib/.SchLib), `pcb_` (.PcbDoc aberto), `sch_` (.SchDoc aberto),
`obj_` (pelo tipo de objeto), `proj_` (projeto). Errar o prefixo pode agir em
outro documento aberto. Antes de trabalhar num tipo de documento, chamar
`tool_guide` com `document_kind`; antes de concluir que algo é impossível,
chamar `tool_guide` com a tarefa. API primeiro; `app_ui`/`app_menu` (dirigir
diálogos) só quando não há rota de API. Lotes via `items` (até 200 por chamada,
um único undo). Unidades: `length_units` (mil padrão; usar `mm` explícito).

Obter o schema antes de invocar: `tool_catalog(query="<nome>", with_schema=True)`
— nomes de argumentos não são óbvios (`current_amps`, não `current_a`).

## Matriz por operação

Legenda de teste: **T** = testado ao vivo numa placa descartável
(01/12/2026, `sandbox.PcbDoc` 50×30 mm, 11 peças), com resultado registrado em
[../workflows/layout-iteration-loop.md](../workflows/layout-iteration-loop.md);
**N** = só catálogo — validar em documento descartável antes de usar em placa
real (ver § Validação).

| Operação | Ferramenta(s) | Maturidade | Teste |
|---|---|---|---|
| Ping / estado | `app_ping`, `app_get_status` | offline / live | T |
| Criar projeto e documento descartáveis | `proj_create`, `app_create_document` | live | T |
| Focar uma placa | `pcb_focus_board(board_path)` | live | T |
| Abrir/ativar documentos | `proj_open`, `app_set_active_document`, `app_list_documents` | live | N |
| Alterações não salvas | `app_edited_documents` | live, readonly | N |
| Checkpoint / undo de sessão | `app_checkpoints` (make/list/restore), `app_checkpoint` | live | T (make, restore) |
| Trava entre sessões | `app_document_owners`, `app_claim_document`, `app_release_document` | live | T (`app_document_owners`) |
| Estado completo da placa em um arquivo | `pcb_save_board_text` (json) | live | T |
| Backup em disco | `pcb_save_copy_as`, `sch_save_copy_as` | live | N |
| Consultar esquemático/conectividade | `proj_get_connectivity(_many)`, `proj_get_nets`, `proj_get_net_items`, `sch_get_active_net` | simulator/live | N |
| Netlist | `proj_export_netlist`, `list_nets` | simulator | N |
| Componentes / pads / coordenadas | `pcb_get_components`, `pcb_get_pad_properties`, `pcb_get_component_pads`, `pcb_export_coordinates`, `list_components` | live/simulator | T (`pcb_get_components`, `pcb_get_pad_properties`) |
| Contorno | `pcb_get_board_outline`, `pcb_set_board_shape` | live | T |
| Biblioteca de footprints | `lib_get_footprints` | live | T |
| Trilhas / vias / polígonos | `pcb_get_copper`, `pcb_get_vias`, `pcb_get_polygons`, `obj_query` | live/simulator | T (`pcb_get_copper`, com `layer` e paginação) |
| Regras / classes | `pcb_get_design_rules`, `pcb_get_net_classes`, `pcb_find_dominant_rule`, `pcb_drc_rules` | live | N |
| Stackup | `pcb_get_layer_stackup`, `pcb_physical_stack`, `pcb_layer_stack_manager` | live | N |
| Keepouts / regiões | `pcb_get_board_regions`, `pcb_get_board_outline` | live | N |
| Modelos 3D | `proj_component_models`, `footprint_check_3d_model` (offline) | live / offline | N |
| Colocar peças | `pcb_place_components` | live | T (ver armadilha de unidade) |
| Mover / girar / alinhar | `pcb_move_components`, `pcb_align_components`, `pcb_distribute_components`, `pcb_flip_component` | simulator/live | T (`pcb_move_components`, `pcb_flip_component`) |
| Plano de placement | `pcb_plan_placement` (dry-run padrão; `apply`) | live | T (dry-run: devolveu plano ILLEGAL; nunca aplicar sem gate) |
| Criar trilhas / vias | `pcb_place_tracks`, `pcb_place_vias`, `pcb_place_arcs`, `route_plan` (offline, planejamento) | simulator / offline | T (`pcb_place_tracks`, `pcb_place_vias`) |
| Largura por rede | `pcb_set_track_width(net_name, width_mils)` | live | T (alarga **todos** os segmentos, inclusive entradas de pad fino) |
| Editar / remover trilhas e vias | `obj_modify`, `obj_batch_modify`, `obj_delete`, `pcb_unroute`, `pcb_delete_object`, `pcb_cleanup_tracks`, `pcb_tidy_tracks` | live/simulator | T (`pcb_unroute` por rede, `pcb_delete_object`, `pcb_tidy_tracks` dry_run) |
| Polígonos / repour | `pcb_place_polygon*`, `pcb_modify_polygon`, `pcb_repour_polygons` | live | N |
| Serigrafia | `pcb_place_text`, `pcb_set_text_style`, `pcb_auto_position_text`, `pcb_resize_designators` | live | N |
| Obstáculos / colisões | `pcb_check_placement_collision`, `pcb_measure_clearance`, `pcb_get_clearance_violations` | live | T (`pcb_check_placement_collision`) |
| Comprimentos | `pcb_get_trace_lengths`, `pcb_tune_length` | live | N |
| ERC / DRC | `run_erc`, `proj_run_erc`, `run_drc`, `pcb_run_drc`, `pcb_smart_drc` | live | N |
| Auditoria de layout | `pcb_layout_audit(expect_file)`, `review_design`, família `audit_*` (34) | live | T (`pcb_layout_audit`, `audit_find_signal_vias_without_return`) |
| Exportar camadas / imagens | `pcb_render_png`, `pcb_render_svg`, `pcb_render_3d`, `proj_export_pdf`, `proj_export_image` | live | T (`pcb_render_svg`) |
| BOM | `proj_get_bom`, `proj_export_bom_html`, `design_generate_bom` (plano) | simulator/live | N |
| Fabricação | `proj_generate_fab_package`, `proj_run_outjob`, `proj_export_jlc_assembly`, `proj_export_step`, `pcb_gerber_options` | live | N |
| Comparar revisões | `proj_compare_sch_pcb`, `proj_get_differences`; offline: `scripts/compare_revisions.py`, `scripts/compare_netlists.py` | live / harness | N / T (testes unitários) |
| Calculadoras | `pcb_calc_*` (16) | offline | T (`pcb_calc_track_current_capacity`: 20 mil, 1 oz, ext., ΔT 10 °C → 1,464 A; confere com `scripts/hwlib/calc.py`) |
| Perfis de fabricante embarcados | `design_list_fab_vendors`, `design_fab_vendor_profile`, `design_list_stackups`, `design_get_stackup`, `design_synthesize_rules` | offline | T (`design_list_fab_vendors`: 15 fabricantes, JLCPCB com 36 stackups) |
| Simuladores | `design_simulators`, `design_simulate_deck`, `sim_*` | offline / live | T (nenhum simulador batch instalado) |
| Peças e datasheets | `part_search`, `part_fetch`, `datasheet_fetch`, `datasheet_find_pages` | offline | N |
| Fluxo autônomo do eda-agent | `design_next_action`, `design_session_*` (skill `hardware/eda-agent/skills/autodesign`) | offline | N |

Lista completa: `python scripts/build_capability_matrix.py references/data/altium-tool-catalog.json`.

## Armadilhas verificadas (01/12/2026)

| Armadilha | O que aconteceu | Como evitar |
|---|---|---|
| Unidade de entrada | Com a sessão em mm, `pcb_place_components` e `pcb_set_board_shape` leram os números como mil: peças a 0,1–1,8 mm e contorno de 1,27 × 0,76 mm | `length_units(to="mil")` antes de escrever e coordenadas em mil; conferir a posição relida |
| Unidade das respostas | Respostas vêm na unidade da sessão (`length_units`); `pcb_get_copper` vem em coordenadas internas (`coord_per_mil` = 10000) | `altium_to_neutral.py` lê a unidade de cada resposta; nunca supor |
| Colisão inclui texto | `pcb_check_placement_collision` usa a caixa com designador e comentário: acusou colisão a 0,3 mm de folga real de cobre | usar a resposta para decidir, mas medir o gap de pads com `check_layout_rules.py` |
| Apagar por ponto | `pcb_delete_object(x,y)` com cobre sobreposto apagou a trilha vizinha (`others_as_close: 2`) | apagar só onde a coordenada é única; senão `obj_query`/`rows_read` por id, ou `pcb_unroute` da rede |
| Largura por rede | `pcb_set_track_width` alargou a entrada de pads de 9,4 mil: DRC 19→26 | alargar só o corpo; entrada de pad fino com pescoço ≤ 1 mm |
| Planejador | `pcb_plan_placement` devolveu plano ILLEGAL (sobreposições 3→6, HPWL +13 %) e chamou R2/D1 de desacopladores | dry-run sempre; candidato passa por `compare_layouts.py` |
| Leituras não gravam arquivo | `pcb_get_*` só respondem na conversa | montar o bundle de captura e converter (eda-agent-integration.md) |
| Auditoria exige alvo | `pcb_layout_audit` sem `expect_file` falha | passar o caminho da placa |
| `lib_get_footprint_primitives` | não devolve pads | pads só depois de colocar, via `pcb_get_pad_properties` |
| Teto de 500 pads | `pcb_get_pad_properties` devolve no máximo 500 pads sem avisar (cabeça v2: 511) | `rows_read(doc="pcb", kind="pad", fields=..., limit=5000)`: vem em mm, com `more`; converter as linhas para o formato do bundle |
| Unidade ausente | `pcb_get_components`, `pcb_get_pad_properties` e `pcb_get_board_outline` responderam em mil sem `length_units` com a sessão em mm | conferir pela ordem de grandeza (placa de 50 mm ≈ 1969 mil) antes de converter |
| Resposta grande | respostas acima do limite vão para um arquivo em `tool-results/` | ler o arquivo com python; ele é a evidência para o bundle |
| Checkpoint salva o projeto | `app_checkpoints(make)` com `save_first` regravou um `.SchDoc` (hash mudou sem edição). O manifesto mostra que a **pasta inteira** do projeto é copiada, `-v2.PcbDoc` inclusive | esperar hash novo; backup em disco do documento antes |
| Restore age no projeto em foco | `restore` não recebe caminho; resolve a pasta por `project.get_project_path` | conferir `proj_get_focused` imediatamente antes (§ Portão e recuperação) |
| Foco muda depois do restore | o projeto reabre sem documentos e o documento ativo passou a ser a placa real aberta ao lado | reativar com `app_set_active_document` e repetir o portão |
| Argumento errado | `pcb_move_components` sem `moves` respondeu `ok:false` sem tocar no Altium; `pcb_unroute` exige `expect_file` | ler o resultado por item; passar `expect_file`/`board_path` sempre que existir |
| Argumento desconhecido é ignorado | `pcb_unroute(net="V1V8", expect_file=…)` respondeu ok e desfez **as 9 redes** da placa (25 trilhas, 6 vias); o filtro de rede não existe com esse nome | para uma rede, `items` com o nome certo do argumento (conferir `tool_catalog(with_schema=True)`); sempre `compare_board_state.py` depois de um lote |
| Polígono novo sem cobre | `pcb_place_polygon_rect` devolveu `poured:false` | `pcb_repour_polygons` e conferir `pieces_after` |
| Diálogo de polígonos | `pcb_run_drc` com cobre novo abriu "modified (but not repoured) polygons"; com `EDA_AGENT_UI_AUTOMATION` desligado o agente não responde | `pcb_repour_polygons(board_path)` antes do DRC |
| Via de costura sozinha | via de +3V3 só no plano deu `NetAntennae` | ligar a via a trilha ou pour da mesma rede (ex.: GND no pour da face inferior) |
| Tenda de via | `obj_modify` com `IsTenting_*` respondeu sucesso e não mudou nada; vias novas saem sem tenda | `pcb_set_via_tenting(points=[{x,y}] em mil absoluto, net, top, bottom)` |
| `pcb_pours_at` | pontos em mm (sessão) não acharam nada | passar x/y em mil absoluto |
| `tool_guide(document_kind="board")` | erro interno (`'str' object has no attribute 'get'`) | usar `tool_catalog(with_schema=True)` e a docstring no código do eda-agent |

## Capacidades ausentes ou não demonstradas

- Escritas e restore demonstrados só em placa descartável (restore: 01/12/2026,
  componente, trilhas, vias, polígono e regra voltaram; netlist idêntica).
- Leitura direta de `.PcbDoc`/`.SchDoc` fora do Altium: **não suportada** — formato
  binário OLE. Os scripts do harness trabalham sobre exportações (CSV de BOM/PnP,
  netlist Protel, Gerber/Excellon) e sobre arquivos KiCad (texto).
- Simulação SPICE em lote: indisponível até instalar ngspice ou LTspice (pedir
  autorização ao usuário).

## Validação de operações de escrita

Antes de usar uma ferramenta de escrita pela primeira vez numa placa real:

1. Criar documento descartável (`app_create_document` ou `pcb_save_copy_as` para
   uma pasta de teste) — nunca a placa real.
2. Registrar estado anterior (consulta + contagens).
3. Executar a operação.
4. Registrar estado posterior, conectividade (`pcb_get_unrouted_nets`), erros e
   se o undo/checkpoint restaura.
5. Anotar o resultado em `templates/tool-validation-log.md` e mudar a coluna
   "Teste" desta matriz para T com data.

## Segurança

Um agente por documento; checkpoint antes de lote; nunca editar binário fora do
Altium; sincronizar esquemático→PCB só por ECO (`proj_sync_pcb` gera a ECO; revisar
antes de executar); ferramentas `modal` exigem resposta ao diálogo que abrirem
(`app_list_open_dialogs`).

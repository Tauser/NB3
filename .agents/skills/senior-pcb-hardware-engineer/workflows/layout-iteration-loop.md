# Workflow: layout-iteration-loop (motor de toda escrita no PCB)

Usado por placement-redesign, manual-routing, power-routing,
critical-signal-routing, silkscreen-redesign e complete-pcb-redesign para
**modificar, verificar e corrigir** em ciclos curtos. Integração e divisão de
papéis: [eda-agent-integration.md](../references/eda-agent-integration.md).

**Entradas**: PcbDoc aberto no Altium; escopo autorizado (peças/redes);
arquivo de regras (`templates/layout-rules.example.json` adaptado); pares
críticos e peças travadas (`compare_layouts.py --pairs`); contratos de pino
quando houver NC intencional.
**Pré-condições**: Preparação segura (README); ferramenta de escrita já marcada
**T** em [altium-automation.md](../references/altium-automation.md) ou
validada antes numa cópia descartável; `length_units` conferido.
**Ferramentas**: `pcb_focus_board`, `length_units`, `app_checkpoints`,
`pcb_get_components`, `pcb_get_pad_properties`, `pcb_get_copper`,
`pcb_get_board_outline`, `pcb_layout_audit(expect_file)`,
`pcb_check_placement_collision`, `pcb_plan_placement` (dry-run),
`pcb_tidy_tracks(dry_run)`, `pcb_move_components`, `pcb_place_tracks`,
`pcb_place_vias`, `pcb_set_track_width`, `pcb_unroute`, `pcb_delete_object`,
`pcb_render_svg`, `pcb_save_board_text`, `app_document_owners`,
`app_edited_documents`, `proj_get_focused`; `scripts/capture_board.py`,
`guard_board.py`, `compare_board_state.py`, `check_layout_rules.py`,
`compare_layouts.py`, `connectivity_snapshot.py`, `connectivity_report.py`.

## Sequência

1. **Foco e unidade.** `pcb_focus_board(board_path)`; `length_units` (o eda-agent
   devolve mm/mil conforme a sessão; algumas entradas são sempre mil, ver
   armadilhas). Passe `board_path` nas escritas que aceitam.
2. **Baseline.** Captura (`capture_board.py build`) → `check_layout_rules.py
   --rules` + `connectivity_report.py --before snap0.json` +
   `connectivity_snapshot.py --save snap0.json` + `pcb_layout_audit`.
   Salve tudo em `evidence/<data>/before/`. Conte DRC, conectividade, pad_entry
   e loops: esses números são o piso que nenhum passo pode piorar.
3. **Planejar um defeito por vez**, do mais grave (P0→P4, ordem de
   prioridades da SKILL). Escreva a mudança em coordenadas antes de executar.
4. **Simular o que der**: `pcb_check_placement_collision` para cada posição
   nova (a caixa inclui o texto do designador); `pcb_plan_placement` e
   `pcb_tidy_tracks` em dry-run; `pcb_route_simulate` para achados de rota.
   Candidato de placement: monte o JSON neutro e rode `compare_layouts.py
   baseline cand --pairs` — só segue se o veredito for `adopt_candidate`.
5. **Portão antes de cada lote** (§ Portão e recuperação): backup em disco,
   identidade conferida, depois `app_checkpoints(action="make",
   args={"label": …, "project_path": …})`.
6. **Aplicar em lote** (uma chamada com `items`/lista = um undo). Antes de
   `pcb_delete_object` por coordenada, confirme que só há um objeto ali:
   se a resposta trouxer `others_as_close > 0`, o apagado pode ter sido outro.
   Leia o resultado **de cada item**; qualquer falha segue § Falha parcial.
7. **Reler** a placa inteira (`capture_board.py build` de novo; é uma chamada
   só) e conferir `capture_board.py fresh`.
8. **Medir de novo** com as mesmas ferramentas do passo 2 e comparar com o piso:
   - `connectivity_snapshot.py --before snap0.json` precisa dar `unchanged: true`
     (fora de ECO aprovada), **e** `connectivity_report.py` com os seis
     verdictos `passed` (o hash não prova continuidade de cobre);
   - nenhum contador do `pcb_layout_audit` pode subir;
   - os achados alvo precisam sumir.
9. **Decidir**: melhorou sem piorar nada → registrar e seguir; piorou algo →
   corrigir a regressão no mesmo ciclo ou `app_checkpoints` restore.
10. **Passe visual** a cada bloco: `pcb_render_svg`/`pcb_render_png`; olhar
    entrada de pads, cantos, laços e serigrafia.
11. Repetir 3–10 até o escopo fechar. No fim, before/after em
    `templates/before-after-comparison.md`.

**Evidências**: bundles e JSONs antes/depois, saídas do `pcb_layout_audit`,
hash do snapshot, renders, lista de checkpoints, tabela de achados fechados com
"como fechar" cumprido.
**Aceite**: achados do escopo fechados; snapshot inalterado (ou diferença =
ECO); nenhuma métrica nativa ou do harness pior que o baseline; regressões
residuais listadas com causa.
**Bloqueadores**: ferramenta de escrita nunca validada (validar em cópia
primeiro); planejador devolve plano ILLEGAL; correção exige mudar esquemático
(vira ECO).
**Recuperação**: § Portão e recuperação.

## Portão e recuperação

**Antes de cada lote** (e antes de um restore):

1. `guard_board.py record PLACA --project PRJ --backup evidence/<data>/backup/
   -o id.json` com a placa salva (refaça após cada lote salvo).
2. Salve as respostas de `app_get_active_document`, `proj_get_focused`,
   `app_document_owners` e `app_edited_documents`.
3. `guard_board.py verify id.json --active … --focused … --owners … --edited …`.
   Saída 1 = não escrever. A trava entre sessões é a nativa do eda-agent
   (expira com 10 min parado, por isso se confere a cada lote); ela não vê
   edição feita à mão no Altium: o hash do arquivo cobre o que foi salvo.
4. Estado de referência: `pcb_save_board_text(path=…, format="json")` e a
   resposta de `pcb_get_design_rules`.

**Falha parcial** (algum item falhou, erro, timeout ou resposta incompleta):

1. Parar. Itens anteriores ao que falhou **continuam aplicados**.
2. Reler o estado (`pcb_save_board_text`) e rodar `compare_board_state.py`
   contra a referência: a diferença é o que de fato mudou, não o que a
   resposta disse.
3. Diferença igual ao que se pediu nos itens ok: registrar e corrigir só o que
   falhou. Qualquer outra coisa: restore.
4. Sem resposta do Altium: `app_ping` e `app_list_open_dialogs` antes de
   repetir qualquer escrita.

**Restore** (validado em 01/12/2026 numa placa descartável):

1. `proj_get_focused` precisa ser o projeto do checkpoint. O restore **não
   recebe caminho**: age no projeto em foco e escreveria os arquivos na pasta
   de outro projeto.
2. `app_checkpoints(action="restore", args={"checkpoint_id": …})`. Fecha o
   projeto sem salvar e reabre sem documentos.
3. O foco muda sozinho (foi parar na placa real aberta ao lado):
   `app_set_active_document(file_path, project_path)` e repetir o portão antes
   de qualquer outra escrita.
4. Provar a volta com `compare_board_state.py referência atual
   --rules-before … --rules-after …`. O hash do arquivo **muda** no restore
   (o Altium regrava), então não serve de prova.
5. Se o restore falhar (`not_restored`, `missing_blobs`): fechar o documento e
   copiar o backup do passo 1 por cima, depois comparar.

## Exemplo validado (01/12/2026, placa descartável)

| Passo | Ação | Resultado medido |
|---|---|---|
| C3 a 11,5 mm do U2.5 (BR-01/DC-001) | colisão checada → `pcb_move_components` → `pcb_unroute(V1V8)` → trilha de 10 mil | gap 0,3 mm; laço 23207→6160 mil² (9,9→4,2 nH) |
| Via de GND dentro do pad C4.2 (VP-001) | `pcb_delete_object(via)` → via + trilha fora do pad | VP-001 fechado |
| VIN a 6 mil para 1 A (PW-001) | `pcb_set_track_width(40)` | PW-001 ok, **mas DRC 19→26 e 2 `wider_than_pad`** |
| Regressão | estreitamento de 8 mil ≤ 1 mm na entrada do U1 | DRC 26→20, `wider_than_pad` 0, PW-002 info |
| Conectividade | `connectivity_snapshot.py --before` | hash idêntico em todos os passos |

Medido com as regras da v2.0. Na v2.1 o pescoço de 8 mil a 1 A deixa de ser
"info": PW-002 o avalia como trecho comum (≈ 0,77 A de capacidade) e acusa
erro; a 0,5 A continua aceito. Comprimento curto não dá crédito.

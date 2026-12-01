# Scripts determinísticos

Python ≥ 3.10, só biblioteca padrão. Todos são **somente leitura** sobre as
entradas (exceções explícitas abaixo), imprimem JSON
(`tool, inputs, summary, metrics, findings[], limitations[]`) e aceitam `-o
arquivo.json`. Códigos de saída: `0` sem erros, `1` há findings de severidade
`error`, `2` entrada inválida.

Rodar com `python -I scripts/<script>.py ...` (modo isolado) a partir da pasta
da skill ou com caminho absoluto.

| Script | Entrada | O que faz |
|---|---|---|
| `audit_bom.py` | BOM CSV (Altium, JLC, KiCad, genérico) | MPN/fabricante faltando, designators duplicados, qty × designators, ciclo de vida, diversidade, passivos < 0603, DNP |
| `analyze_placement.py` | PnP CSV, `.kicad_pcb` ou board JSON | rotações, posições duplicadas, fora/perto da borda, faces, consistência de orientação, HPWL, distância de desacoplamento |
| `analyze_routing.py` | `.kicad_pcb` ou board JSON | ângulos, cantos agudos, segmentos curtos, transições de largura, pontas soltas, vias sem trilha, comprimento por classe, larguras/vias vs perfil |
| `audit_pcb.py` | `.kicad_pcb` ou board JSON | placement + routing + netlist contra referência num relatório |
| `validate_footprints.py` | `.kicad_mod` (+ spec JSON do datasheet) ou pasta `.pretty` | pads/pitch/dimensões vs spec; courtyard, fab, referência, 3D, pino 1, furo THT |
| `altium_to_neutral.py` | bundle de respostas do eda-agent (`pcb_get_components`, `pcb_get_pad_properties`, `pcb_get_copper`, `pcb_get_board_outline`) | board JSON neutro em mm; lê a unidade de cada resposta; descarta primitivas de footprint e camadas não-cobre |
| `capture_board.py` | dump de `pcb_save_board_text` + contagens nativas + `app_edited_documents` | `build`: board JSON neutro com pads soltos, travas, polígonos (cobre e furos), pontos de teste; recusa captura incompleta, de outra placa ou sem unidade. `fresh`: hash do arquivo mudou? `compare`: segunda captura independente |
| `guard_board.py` | placa + respostas de foco, donos e edição | `record`: hash e backup. `verify`: portão de cada lote (documento ativo, projeto em foco, dono, arquivo mudou) |
| `compare_board_state.py` | dois dumps (+ regras antes/depois) | o que existe só de um lado, por tipo, e a pertinência de cada rede: prova de restore e de lote |
| `connectivity_report.py` | board JSON da captura (+ snapshot, esquemático, não roteados, DRC) | seis verdictos separados: lógico, físico (cobre), esquemático×PCB, não roteados, curtos, polígonos |
| `check_layout_rules.py` | board JSON + regras JSON | regras que o `pcb_layout_audit` não cobre: PW-001…005 corrente real por elemento (rede resistiva), BR-* near/apart, DC-001/002/003, NS-001, DT-001, TP-001, VP-001, VG-001, KO-001 ([layout-rules.md](../references/layout-rules.md)) |
| `compare_layouts.py` | baseline + candidatos (board JSON) + pares | ranking lexicográfico: legalidade → pares críticos → HPWL → grade; empate mantém o baseline |
| `connectivity_snapshot.py` | board JSON (+ contratos, + snapshot anterior) | hash SHA-256 pino→rede, contratos (rede ou NC com motivo), diff antes/depois |
| `compare_netlists.py` | Protel `.NET`, netlist KiCad, JSON, board JSON neutro ou `.kicad_pcb` | equivalência elétrica por conjunto de pinos; renomeações separadas de mudanças |
| `estimate_power_budget.py` | JSON da árvore de alimentação | correntes por trilho, corrente de entrada dos conversores, dissipação de LDO, margens (médio e pico) |
| `validate_manufacturing.py` | pasta Gerber/Excellon + perfil | camadas presentes, abertura mínima desenhada em cobre/silk, furo mínimo vs `fab_limits` (erro) e `design_targets` (aviso) |
| `validate_release.py` | release manifest JSON | artefatos presentes, hashes, BOM × PnP × DNP, P0/P1 abertos, aprovações. `--write-hashes` grava **só** o manifest |
| `compare_revisions.py` | BOM e/ou PnP antigos e novos | adicionados, removidos, movidos, girados, trocados de face, mudanças de valor/MPN/DNP |
| `quality_score.py` | review JSON | Engineering Quality Score com cobertura separada; P0/P1 → BLOCKED |
| `build_capability_matrix.py` | dump do `tool_catalog` do eda-agent | tabela de ferramentas por categoria/maturidade/interação |
| `validate_skill.py` | pasta da skill | frontmatter, pastas, links e caminhos internos, seções dos workflows, perfis, agentes, testes por script |
| `install_skill.py` | alvo (`claude-project`, `claude-user`, `codex-user`) | instala a skill/agentes; **dry run** por padrão, `--apply` copia, nunca apaga, não sobrescreve cópia diferente sem `--force` |

Biblioteca comum em `hwlib/`: `tables` (CSV), `kicad` + `sexpr` (KiCad),
`netlist`, `gerber` (Gerber/Excellon), `calc` (IPC-2221 legado, resistência de
cobre e via, LDO), `profiles`, `report`.

## Limitações gerais

- `.PcbDoc`, `.SchDoc`, `.PcbLib` do Altium são binários: não são lidos. Para
  Altium, use o MCP (`pcb_layout_audit`, `run_drc`, `lib_audit_*`) ou exporte
  BOM/PnP/netlist/Gerber e rode os scripts sobre as exportações.
- Clearance entre redes é do DRC do CAD. `connectivity_report.py` mede só se o
  cobre encosta (continuidade e curtos por geometria, pads como retângulos
  arredondados).
- Queda de tensão e calor **dentro** de polígonos não são calculados (nó ideal).
- Corpos 3D e courtyards não vêm no dump: placement usa a extensão dos pads.

## Testes

```
python -m unittest discover -s tests -v
```

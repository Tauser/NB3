# Liberação para fabricação (DR6)

## Pacote (conforme exigência do fabricante/montador)

| Artefato | Origem típica no Altium | Verificação |
|---|---|---|
| Gerber RS-274X (ou X2) | OutJob / `proj_generate_fab_package` | `scripts/validate_manufacturing.py` (camadas presentes, aberturas mínimas) + visualizador |
| NC Drill (Excellon) | OutJob | furo mínimo, contagem, PTH/NPTH separados |
| IPC-2581 ou ODB++ | OutJob | quando o fabricante aceitar; preferível a Gerber por carregar stackup e netlist |
| BOM | ActiveBOM / `proj_get_bom` | `scripts/audit_bom.py` |
| Pick and Place | OutJob / `proj_export_jlc_assembly` | `scripts/analyze_placement.py`; designators = BOM |
| Assembly drawings | Draftsman / PDF | polaridades e DNP visíveis |
| Fabrication drawing | Draftsman | contorno cotado, furos, stackup, notas |
| Stackup e impedâncias | Layer Stack Manager / `pcb_export_stackup_csv` | igual ao pedido |
| Notas de fabricação | texto | material, espessura, cobre, acabamento, máscara/silk, classe IPC, impedância, tolerâncias |
| STEP | `proj_export_step` | conferido no CAD mecânico |
| Relatórios ERC e DRC | `proj_run_erc`, `pcb_run_drc` | zero erros ou exceções justificadas |
| Lista DNP e variantes | ActiveBOM | coerente com BOM e PnP |
| Alternativas aprovadas | approved parts list | validadas conforme [component-selection.md](component-selection.md) |
| Bring-up e testes | `templates/bring-up-plan.md`, `evt.md` | presentes |
| Release manifest | `templates/release-manifest.json` | `scripts/validate_release.py` (hash, presença, consistência) |
| Histórico de revisões | ECOs | revisão da placa = revisão no silk e no manifest |

## Regras

- Verificar os **arquivos efetivamente exportados**, não só o projeto.
- Coerência esquemático ↔ PCB (`proj_compare_sch_pcb`), PCB ↔ BOM ↔ PnP
  (`scripts/validate_release.py`).
- Nunca liberar com P0/P1 aberto.
- **Não fazer pedido de fabricação nem compra** — preparar o pacote e entregar ao
  usuário.

Workflow: `workflows/hardware-release.md`. Checklist: `checklists/dr6-release.md`.

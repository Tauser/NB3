# Workflow: footprint-validation

**Entradas**: biblioteca (.PcbLib/.SchLib ou .kicad_mod), datasheet com desenho
mecânico e land pattern recomendado.
**Pré-condições**: datasheet oficial identificado (revisão + página).
**Ferramentas**: `lib_audit_footprint_vs_datasheet`, `lib_get_pad_geometry`,
`lib_check_pcblib`, `lib_check_schlib`, `footprint_check_package`,
`footprint_compare_pinout`, `footprint_check_3d_model`, `footprint_render_package`;
`scripts/validate_footprints.py` (KiCad + spec JSON).

## Sequência

1. Extrair do datasheet uma **spec JSON** (pads, pitch, dimensões, corpo, altura,
   pino 1) — gravar em evidence/ com a página de origem.
2. Comparar footprint × spec (script ou MCP).
3. Conferir máscara, pasta (EP), courtyard, assembly, silk, origem, rotação zero,
   altura, STEP (alinhamento e dimensões).
4. Conferir símbolo: números, nomes, electrical types.
5. Registrar em `templates/footprint-review.md`; aprovado → catálogo.

**Evidências**: spec JSON com página do datasheet, saída do script/MCP, render do footprint.
**Aceite**: todos os pads dentro da tolerância declarada (ex.: ±0,05 mm), pino 1
correto, courtyard presente, STEP alinhado.
**Bloqueadores**: desenho do datasheet ambíguo → pedir confirmação ao
fabricante/usuário; não "adivinhar".
**Recuperação**: corrigir numa cópia da biblioteca; atualizar a placa via
`pcb_update_footprints_from_library` só após aprovação (ECO).

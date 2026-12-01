# Workflow: manufacturing-review (DR5)

**Entradas**: placa roteada; perfil do fabricante e do montador; BOM e PnP.
**Pré-condições**: DR4 aprovado ou com ressalvas aceitas.
**Ferramentas**: `pcb_run_drc` com regras do `design_targets`, `pcb_get_fab_stats`,
`proj_export_jlc_assembly`, OutJob; `scripts/validate_manufacturing.py`,
`scripts/audit_bom.py`, `scripts/analyze_placement.py`.

## Sequência

1. DRC com metas internas; cada violação classificada (viola fabricante = P1;
   abaixo da meta = exceção justificada ou correção). `pcb_layout_audit` não
   verifica silk-silk, silk-máscara, furo, largura nem folga de componente:
   cobrir com DRC completo e `check_layout_rules.py` (VP-001 via em pad,
   VG-001 via-pad, TP-001 EP, KO-001 carcaças).
2. Exportar Gerber/drill para pasta de verificação; rodar
   `validate_manufacturing.py --profile <perfil>`.
3. DFA ([dfa.md](../references/dfa.md)): fiduciais, faces, rotações, MSL, DNP,
   paste em EPs.
4. DFT ([dft.md](../references/dft.md)): cobertura de TPs.
5. Serviceability ([serviceability.md](../references/serviceability.md)).
6. Checklist DR5 e relatório.

**Evidências**: DRC com metas, saída de `validate_manufacturing.py`, `audit_bom.py`, `analyze_placement.py`, cobertura de TPs.
**Aceite**: nenhuma violação dos limites do fabricante; exceções justificadas;
BOM sem MPN faltante para peças montadas; PnP coerente.
**Bloqueadores**: regra do fabricante desconhecida para tecnologia usada.
**Recuperação**: somente leitura (correções viram MANUAL_ROUTING/ECO).

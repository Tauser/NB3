# Workflow: hardware-release (MANUFACTURING_RELEASE / DR6)

**Entradas**: projeto aprovado em DR5; perfil; revisão a liberar.
**Pré-condições**: nenhum P0/P1 aberto; revisão da placa definida (silk e
parâmetros do projeto iguais).
**Ferramentas**: OutJob (`proj_run_outjob`), `proj_generate_fab_package`,
`proj_export_step`, `proj_export_pdf`, `proj_run_erc`, `pcb_run_drc`,
`proj_compare_sch_pcb`; `scripts/validate_release.py`,
`scripts/validate_manufacturing.py`, `scripts/audit_bom.py`.

## Sequência

1. ERC, DRC, compare esquemático ↔ PCB finais; relatórios salvos.
2. Gerar o pacote ([manufacturing-release.md](../references/manufacturing-release.md))
   numa pasta `release/<placa>-<rev>/`.
3. Verificar os arquivos exportados: `validate_manufacturing.py`, visualizador
   Gerber, `audit_bom.py`, BOM × PnP × DNP.
4. Preencher `templates/release-manifest.json` (o script calcula os hashes com
   `--write-hashes`) e validar com `validate_release.py`.
5. Checklist DR6; relatório; atualizar `STATE.md` e histórico.
6. Entregar ao usuário. **Não** enviar pedido ao fabricante nem comprar.

**Evidências**: relatórios ERC/DRC, saídas de `validate_manufacturing.py`, `audit_bom.py`, `validate_release.py`, manifest com hashes.
**Aceite**: `validate_release.py` sem erros; checklist DR6 aprovado; manifest com
hashes.
**Bloqueadores**: P0/P1 aberto; inconsistência BOM/PnP; arquivo ausente.
**Recuperação**: regenerar o pacote; manifest anterior preservado.

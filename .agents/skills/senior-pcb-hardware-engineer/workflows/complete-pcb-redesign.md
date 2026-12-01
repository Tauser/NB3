# Workflow: complete-pcb-redesign (COMPLETE_REDESIGN)

Revisão física integral preservando requisitos e **netlist**. Mudança elétrica
só com autorização separada (ECO).

**Entradas**: projeto completo; requisitos; perfil; mecânica.
**Pré-condições**: autorização explícita para remover cobre e mover
componentes; Preparação segura; netlist exportada (`proj_export_netlist`) como
referência imutável.
**Ferramentas**: todas de placement e roteamento; `pcb_unroute`;
`scripts/compare_netlists.py`; `scripts/analyze_routing.py`.

## Sequência

1. Backup + checkpoint + netlist de referência + métricas iniciais + renders.
2. Diagnóstico: componentes fixos; redes críticas; trilhas inadequadas
   (autorouter, zigue-zague, vias inúteis); congestionamentos; problemas de
   alimentação e retorno. Registrar em `templates/layout-audit.md`.
3. Revisar DR2 (stackup, classes, regras) se necessário.
4. `workflows/placement-redesign.md` (alternativas e escolha).
5. Remoção **seletiva** por bloco ou classe (`pcb_unroute`), nunca tudo sem
   plano; reconstrução bloco a bloco: `power-routing` → `critical-signal-routing`
   → `manual-routing` para o restante.
6. Verificações incrementais: conectividade e DRC por bloco.
7. Polígonos, stitching, repour.
8. Netlist final × referência (`compare_netlists.py` deve dar zero diferenças
   elétricas); DRC completo; métricas finais; comparação com baseline.
9. Gates DR3–DR5 e revisão independente.

**Evidências**: netlist de referência e final, `compare_netlists.py`, métricas e renders antes/depois, DRC, relatórios de gate.
**Aceite**: netlist idêntica; zero redes não roteadas; DRC limpo ou exceções
justificadas; métricas críticas melhores ou iguais com justificativa; revisão
independente sem P0/P1.
**Bloqueadores**: necessidade de mudança de esquemático → parar, abrir ECR.
**Recuperação**: checkpoint/backup; reconstrução por bloco permite voltar só o
bloco.

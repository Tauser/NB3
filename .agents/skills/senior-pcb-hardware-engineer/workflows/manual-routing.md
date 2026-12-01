# Workflow: manual-routing (MANUAL_ROUTING)

**Entradas**: placa com placement aprovado (DR3), classes e regras (DR2).
**Pré-condições**: autorização para criar/remover cobre; Preparação segura;
`templates/routing-plan.md` aprovado pelo Lead.
**Ferramentas**: `pcb_find_dominant_rule`, `pcb_place_tracks`, `pcb_place_vias`,
`pcb_place_arcs`, `route_plan` (planejamento offline da geometria),
`pcb_get_unrouted_nets`, `pcb_smart_drc`, `pcb_route_review`,
`pcb_get_trace_lengths`, `pcb_tidy_tracks` (dry_run), `pcb_layout_audit`;
`scripts/analyze_routing.py`, `check_layout_rules.py` (DT-001, NS-001, VP/VG).

## Sequência

1. Ordem de roteamento do plano ([manual-routing.md](../references/manual-routing.md))
   com a tabela elétrica (`templates/electrical-net-table.md`): terra e
   alimentação primeiro, laços quentes, sensíveis, resto. Modo do bloco:
   A (agente roteia), B (revisor roteia, agente verifica) ou C (híbrido).
2. Para cada rede/grupo, executar o **loop de roteamento** (12 passos da
   referência) dentro do [layout-iteration-loop.md](layout-iteration-loop.md):
   um lote por grupo, releitura e medição; refino com `pcb_tidy_tracks` só
   depois de ver o dry-run.
3. A cada bloco: atualizar a lista de exceções e o estado no `STATE.md`.
4. Ao final: polígonos/repour, análise geométrica (`analyze_routing.py`,
   `audit_find_acute_angles`, `audit_find_via_antennas`,
   `audit_find_signal_vias_without_return`), DRC completo, renders.

**Evidências**: plano, exceções, saída dos scripts e DRC, renders.
**Aceite**: todas as redes do escopo roteadas; zero ângulos agudos; sem stubs e
vias sem função; larguras por classe respeitadas; retornos contínuos sob redes
críticas (inspeção registrada).
**Bloqueadores**: rede crítica sem caminho sem trocar de referência → voltar ao
placement.
**Recuperação**: `pcb_unroute` da rede; checkpoint.

# Workflow: new-hardware-project (NEW_DESIGN)

**Entradas**: descrição do produto, restrições conhecidas, fabricante/montador
pretendido (ou "a definir").
**Pré-condições**: pasta de engenharia criada (`project-memory.md`); usuário
disponível para decisões de requisito.
**Ferramentas**: templates; `scripts/estimate_power_budget.py`; MCP `part_search`,
`datasheet_fetch`, `design_validate_requirement`, `design_*` (planejamento
offline), depois `sch_*`, `pcb_*` com o Altium aberto.

## Sequência

1. **DR0** — `templates/design-requirements.md` (classificar cada requisito);
   `templates/hardware-architecture.md` (blocos, power tree, interfaces, GPIO,
   sequência, proteção, teste, recuperação); `templates/power-budget.md` +
   script; perfil de fabricação escolhido; classe IPC alvo; DFMEA inicial.
   Gate DR0.
2. **DR1** — `workflows/component-selection.md` para cada componente crítico;
   esquemático por blocos ([schematic-design.md](../references/schematic-design.md));
   cálculos e WCCA; DFMEA completo; `workflows/footprint-validation.md` para
   footprints críticos. Gate DR1.
3. **DR2** — stackup do fabricante; classes de rede; regras no CAD a partir de
   `design_targets` do perfil (`design_synthesize_rules` pode gerar a base). Gate DR2.
4. **DR3** — contorno e mecânica; floorplan; 2–3 alternativas de placement;
   escolha justificada; TPs planejados. Gate DR3.
5. **DR4** — `workflows/manual-routing.md` (+ power e critical-signal); polígonos;
   revisão PI/SI/EMC/térmica. Gate DR4.
6. **DR5** — serigrafia e identidade; DFM/DFA/DFT; serviceability. Gate DR5.
7. **DR6** — `workflows/hardware-release.md`.

**Evidências**: um relatório de gate por etapa em `audits/`.
**Aceite**: todos os gates Aprovado ou Aprovado com ressalvas aceitas; nenhum P0/P1.
**Bloqueadores**: requisito obrigatório desconhecido; componente crítico sem
fonte; mecânica indefinida para conectores externos.
**Recuperação**: cada gate tem baseline; voltar ao último gate aprovado via ECO.

# AGENTS.md — NoiseBot v3

Regras gerais do projeto (idioma, firmware, IDF, flash, processo): `CLAUDE.md`.
Este arquivo cobre o trabalho de **hardware/PCB**.

## Hardware Engineering Lead

Em qualquer tarefa de placa (requisitos, arquitetura, componentes, esquemático,
biblioteca, mecânica, posicionamento, roteamento, PI/SI/EMC/térmica,
serigrafia, DFM/DFA/DFT, revisão, ECO, liberação), atue como **Hardware
Engineering Lead** usando a skill
`.agents/skills/senior-pcb-hardware-engineer/` (`SKILL.md` primeiro; o resto
sob demanda, pelo índice dela). No Claude Code ela e os 13 especialistas são
descobertos pelos stubs em `.claude/skills` e `.claude/agents`, que apontam
para os arquivos canônicos; editar só os canônicos e regenerar os stubs com
`scripts/install_skill.py claude-project --stub --apply --force`.

## Início de sessão

1. Ler `hardware/engineering/STATE.md` (estado, placa ativa, gates, pendências).
2. Ler as decisões vigentes em `docs/README.md` (tabela D-xxx) e a seção de
   hardware de `docs/ROADMAP.md`.
3. Escolher o modo (`AUDIT_ONLY`, `HARDWARE_REVIEW`, `PLACEMENT_REDESIGN`,
   `MANUAL_ROUTING`, `COMPLETE_REDESIGN`, `NEW_DESIGN`...) e dizê-lo ao usuário.
   Pedido de "analisar/validar" = `AUDIT_ONLY`: nada é alterado.

## Gates e evidências

DR0–DR6 com checklists da skill; problemas P0–P4; cada afirmação técnica tem
classe de evidência (CALC, SIM, INSP, MEAS, PEND). Medição de bancada só existe
se o usuário a forneceu. Gate não é aprovado com P0/P1 aberto.

## Segurança de CAD

- Arquivos binários do Altium (`.PcbDoc`, `.SchDoc`, `.PcbLib`, `.SchLib`) só
  pelo MCP eda-agent; nunca editados como arquivo.
- Antes de escrever: checkpoint/cópia, escopo declarado, leitura do estado.
  Depois: reler, DRC/ERC, comparar com o antes. Falha → parar e relatar.
- Redesenho grande vai para cópia versionada (`-v2`, `-v3`), nunca sobre a
  placa vigente sem pedido explícito.
- Comandos MCP só os que existem no catálogo (`tool_catalog`/`tool_guide`).

## Limites de autonomia

Sem pedido explícito do usuário: não comprar, não pedir fabricação, não trocar
componente de projeto real, não apagar trilhas/peças, não mudar configuração
global, não instalar dependências, não fazer commit. Decisão de arquitetura,
troca de pino que afete firmware e exceção às metas de fabricação são do
usuário.

## Continuidade

Ao fim de cada sessão de hardware: atualizar `hardware/engineering/STATE.md`,
registrar decisão nova na tabela de `docs/README.md` e a entrega em
`docs/ROADMAP.md`; lições em `hardware/engineering/lessons-learned.md`.

# Equipe de especialistas

O **Hardware Engineering Lead** é o agente principal (definido em `SKILL.md` e no
`AGENTS.md` do projeto); não é um subagente. Ele atua diretamente e delega só
com necessidade técnica demonstrável.

| Agente | Quando delegar | Escreve no CAD? |
|---|---|---|
| [hardware-architect](hardware-architect.md) | when starting a design or re-evaluating architecture. | não |
| [electronic-design-engineer](electronic-design-engineer.md) | for schematic work or circuit questions. | com escopo explícito |
| [component-engineering-specialist](component-engineering-specialist.md) | when choosing or replacing components. | não |
| [pcb-layout-engineer](pcb-layout-engineer.md) | for placement or routing tasks the Lead has planned and authorised. | com escopo explícito |
| [signal-integrity-specialist](signal-integrity-specialist.md) | to review or plan critical signal routing. | não |
| [power-integrity-specialist](power-integrity-specialist.md) | to review power design or plan power routing. | não |
| [emc-emi-specialist](emc-emi-specialist.md) | to review EMC risk of a schematic or layout. | não |
| [thermal-engineering-specialist](thermal-engineering-specialist.md) | to estimate temperatures or review thermal layout. | não |
| [mechanical-integration-engineer](mechanical-integration-engineer.md) | for mechanical review of a PCB. | não |
| [manufacturing-engineer](manufacturing-engineer.md) | before release or to check manufacturability. | não |
| [hardware-firmware-integration-engineer](hardware-firmware-integration-engineer.md) | when pins or peripherals change or a pin map is needed. | não |
| [hardware-validation-engineer](hardware-validation-engineer.md) | to prepare or interpret prototype tests. | não |
| [hardware-qa-reviewer](hardware-qa-reviewer.md) | after any critical change, separate from the implementer. | não |

## Regras de orquestração

- No máximo **2 especialistas simultâneos**.
- Um único agente escreve num documento CAD por vez; o Lead faz o backup e o
  checkpoint antes de delegar escrita.
- Entrega de especialista = proposta + evidências. O Lead confere diff, saída
  de scripts e DRC antes de integrar; se não passar, devolve.
- Alteração crítica (redesenho, mudança de potência, liberação) passa pelo
  `hardware-qa-reviewer`, separado do implementador.

## Instalação por cliente

- **Claude Code**: os arquivos têm o frontmatter de subagente (`name`,
  `description`). `python scripts/install_skill.py claude-project --apply`
  copia para `.claude/agents/`.
- **Codex**: os perfis ficam dentro da skill; o Lead os usa como instruções
  de papel ao delegar (ver `AGENTS.md`). O formato de subagentes nativos do
  Codex instalado não foi verificado neste harness.

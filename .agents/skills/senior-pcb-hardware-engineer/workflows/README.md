# Workflows

Cada workflow define: Entradas · Pré-condições · Ferramentas · Sequência ·
Evidências · Critérios de aceite · Bloqueadores · Recuperação. Carregue só o
workflow do modo atual.

| Workflow | Modo | Gates |
|---|---|---|
| [new-hardware-project](new-hardware-project.md) | NEW_DESIGN | DR0–DR6 |
| [existing-board-audit](existing-board-audit.md) | AUDIT_ONLY | todos aplicáveis |
| [component-selection](component-selection.md) | COMPONENT_ENGINEERING | DR1 |
| [schematic-review](schematic-review.md) | HARDWARE_REVIEW | DR1 |
| [footprint-validation](footprint-validation.md) | COMPONENT_ENGINEERING / HARDWARE_REVIEW | DR1, DR3 |
| [layout-iteration-loop](layout-iteration-loop.md) | motor de toda escrita no PCB | DR3–DR5 |
| [placement-redesign](placement-redesign.md) | PLACEMENT_OPTIMIZATION | DR3 |
| [complete-pcb-redesign](complete-pcb-redesign.md) | COMPLETE_REDESIGN | DR2–DR5 |
| [manual-routing](manual-routing.md) | MANUAL_ROUTING | DR4 |
| [power-routing](power-routing.md) | MANUAL_ROUTING | DR4 |
| [critical-signal-routing](critical-signal-routing.md) | MANUAL_ROUTING | DR4 |
| [silkscreen-redesign](silkscreen-redesign.md) | SILKSCREEN_REDESIGN | DR5 |
| [mechanical-review](mechanical-review.md) | HARDWARE_REVIEW | DR3 |
| [manufacturing-review](manufacturing-review.md) | MANUFACTURING_RELEASE | DR5 |
| [hardware-release](hardware-release.md) | MANUFACTURING_RELEASE | DR6 |
| [prototype-bring-up](prototype-bring-up.md) | (validação) | EVT |
| [failure-analysis](failure-analysis.md) | (validação) | — |

Passos comuns a todo workflow que escreve no CAD ("Preparação segura"): modo e
escopo confirmados → `app_ping` → `app_edited_documents` → backup
(`pcb_save_copy_as` para `…/backup-<data>/`) + `app_checkpoints` make →
baseline de métricas salvo em evidence/ → componentes fixos identificados e
travados. Recuperação comum: `app_checkpoints` restore ou reabrir o backup.

# Avisos de terceiros

A versão 2.0 desta skill incorpora **ideias, limiares e estruturas** adaptados
dos projetos abaixo, reescritos para o fluxo com o eda-agent. Nenhum código foi
copiado. Nenhum servidor ou ferramenta deles foi instalado. Os créditos ficam
registrados aqui, e cada referência que usa o material cita a origem.

| Projeto | Licença | Commit lido | O que foi aproveitado | Onde |
|---|---|---|---|---|
| [studio-edul/pcb-layout-skill](https://github.com/studio-edul/pcb-layout-skill) — © 2026 studio-edul | MIT | `6292162` | regras de bloco near/apart; elo mais fraco do caminho de potência; tabela de auditoria pós-roteamento (desvio, ruidoso × sensível, via em pad, carcaça de conector); simular antes de aplicar | `references/layout-rules.md`, `scripts/check_layout_rules.py` |
| [scottjeong/altium-claude-skills](https://github.com/scottjeong/altium-claude-skills) — © 2026 ScottJeong | MIT | `586ca3d` | plano converge no desenho antes do PcbDoc; abertura de conector invisível à bbox; passivos perto do dono; sobreposição em faces opostas; justificativa para não instalar um segundo servidor | `references/eda-agent-integration.md`, `references/layout-rules.md` |
| [Seahan1/hardware-agency-agents](https://github.com/Seahan1/hardware-agency-agents) — © 2025 han | MIT | `bc4b65c` | formato do achado (mecanismo de risco, impacto, como fechar; severidade "Question" para falta de evidência) | `references/layout-rules.md` § Formato do achado |
| [aklofas/kicad-happy](https://github.com/aklofas/kicad-happy) — © 2025 Andrew Klofas | MIT | `6b9767e` | IDs e limiares de EMC/desacoplamento (DC-001/002/003, vias em EP); rótulos de confiança | `references/layout-rules.md`, `scripts/check_layout_rules.py` |
| [M-R-Abedini/Electronics_AI](https://github.com/M-R-Abedini/Electronics_AI) — © 2026 M-R-Abedini (derivado do eda-agent, Apache-2.0) | MIT | `61bbdd7` | snapshot de conectividade com hash e contratos de pino; comparação lexicográfica em camadas com empate que mantém o baseline; números de serigrafia IPC-7351 | `scripts/connectivity_snapshot.py`, `scripts/compare_layouts.py`, `references/silkscreen-standard.md` |
| [ChengminLi/AI-PCB-layout](https://github.com/ChengminLi/AI-PCB-layout) — ChengminLi | **CC BY 4.0** | `e1b9a64` | tabela elétrica de redes (nós, ramos, sensíveis); modos de roteamento A/B/C; roteamento por blocos com gate; relatório de passo aprovar/mudar/refazer/parar | `templates/electrical-net-table.md`, `workflows/manual-routing.md` |

## MIT

Para os projetos MIT acima: "Permission is hereby granted, free of charge, to
any person obtaining a copy of this software and associated documentation
files … The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software." O texto
completo está no `LICENSE` de cada repositório.

## CC BY 4.0 (AI-PCB-layout)

Material adaptado de *AI-PCB-layout*, de ChengminLi, sob
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Alterações: tradução
para PT-BR, condensação e integração ao laço de iteração com o eda-agent. O
original não endossa este uso.

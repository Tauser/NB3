# Método de revisão, severidade e Engineering Quality Score

## Gates

| Gate | Escopo | Checklist |
|---|---|---|
| DR0 | Requisitos e arquitetura | `checklists/dr0-requirements-architecture.md` |
| DR1 | Esquemático, componentes, cálculos | `checklists/dr1-schematic-components.md` |
| DR2 | Stackup e regras | `checklists/dr2-stackup-rules.md` |
| DR3 | Placement e mecânica | `checklists/dr3-placement-mechanical.md` |
| DR4 | Roteamento, PI, SI, EMC | `checklists/dr4-routing-pi-si-emc.md` |
| DR5 | Serigrafia, DFM, DFA, DFT | `checklists/dr5-silk-dfm-dfa-dft.md` |
| DR6 | Liberação de fabricação | `checklists/dr6-release.md` |

Cada gate registra (`templates/design-review.md`): checklist, requisitos,
evidências, problemas, severidade, correções, exceções justificadas,
limitações, pendências, resultado.

**Estados**: Aprovado · Aprovado com ressalvas (só P2–P4 abertos, aceitos) ·
Bloqueado (P0/P1 aberto) · Não verificado (sem evidência) · Não aplicável
(justificado). Ausência de evidência = Não verificado, **nunca** Aprovado. DRC
sem erros não aprova um gate sozinho.

Separar no relatório: verificações **executadas** (com ferramenta e saída),
revisões estáticas (inspeção) e simulações/medições ainda necessárias.

## Severidade

| Nível | Significado | Efeito |
|---|---|---|
| P0 | Risco crítico de segurança ou dano | bloqueia tudo |
| P1 | Bloqueador funcional ou de fabricação | bloqueia liberação |
| P2 | Problema relevante de confiabilidade ou qualidade | corrigir ou aceitar formalmente |
| P3 | Organização, manutenção, acabamento | corrigir quando viável |
| P4 | Oportunidade futura | backlog |

## Auditoria independente

Alterações críticas: implementação e revisão separadas (agente
`hardware-qa-reviewer` ou outra sessão). O revisor usa evidências do CAD,
scripts determinísticos e referências oficiais; não aprova com base só no
relatório do implementador.

## Controle visual

Inspecionar e, quando possível, gerar imagens antes/depois de: Top, Bottom,
camadas internas, planos, polígonos, máscara, pasta, serigrafia, assembly, 3D e
Gerbers (`pcb_render_png`, `pcb_render_svg`, `pcb_render_3d`).

## Métricas antes/depois (`templates/before-after-comparison.md`)

Redes não roteadas; DRC; ERC; comprimento total e por classe; vias; trocas de
camada; ocupação; congestionamento; loops críticos; clearances; capacidade de
corrente; continuidade de referências; colisões; cobertura de TPs; qualidade da
serigrafia; consistência e disponibilidade da BOM. Métrica melhorada só conta se
os requisitos continuam atendidos.

## Engineering Quality Score

Implementado em `scripts/quality_score.py`. Pesos iniciais (configuráveis):

| Domínio | Peso |
|---|---|
| Integridade elétrica | 20 % |
| Power integrity | 15 % |
| Signal integrity e EMC | 15 % |
| Componentes | 10 % |
| Placement e routing | 10 % |
| DFM e DFA | 10 % |
| Mecânica e térmica | 8 % |
| Testabilidade e manutenção | 7 % |
| Serigrafia e identidade visual | 5 % |

Cada critério recebe nota 0–5 **e** um status de verificação. Critério
não verificado conta 0 na nota e reduz a **cobertura** (relatada à parte:
peso verificado / peso total). P0/P1 aberto → resultado "BLOQUEADO"
qualquer que seja a nota. A nota é instrumento interno de comparação entre
revisões, não certificação.

# Memória do projeto e continuidade entre sessões

O harness não depende do histórico de conversa. Cada projeto de hardware mantém
uma pasta de engenharia com **uma fonte oficial por categoria**. Se o projeto já
tem um lugar oficial para uma categoria (ex.: tabela de decisões no README de
docs, roadmap), ele continua sendo a fonte — a pasta de engenharia aponta para
ele em vez de duplicar.

## Estrutura padrão (`<projeto>/hardware/engineering/`)

| Categoria | Fonte oficial padrão | Conteúdo |
|---|---|---|
| Estado atual + handoff | `STATE.md` | placa(s) em curso, modo, gate atual, último baseline, próximos passos, bloqueios — **ler primeiro** |
| Requisitos | `requirements.md` | instância de `templates/design-requirements.md` |
| Arquitetura | `architecture.md` | power tree, budget, mapas |
| Componentes | `parts/approved-parts.md` + BOM do CAD | peças aprovadas e alternativas |
| Decisões | tabela de decisões do projeto (ou `decisions.md`) | decisão, data, motivo, alternativa descartada |
| Placement / routing | `boards/<placa>/placement.md`, `routing-plan.md` | floorplan, alternativas, classes, plano |
| Auditorias | `boards/<placa>/audits/AAAA-MM-DD-<gate>.md` | relatórios de gate |
| Evidências | `boards/<placa>/evidence/` | saídas JSON dos scripts, imagens, relatórios DRC/ERC |
| Pendências | seção "Pendências" do `STATE.md` | lista única |
| Revisões / ECO | `eco/ECO-NNN.md` | mudanças pós-baseline |
| Validação de ferramentas | `tool-validation-log.md` | resultados de operações CAD testadas |
| Lições aprendidas | `lessons-learned.md` | problema → regra preventiva (ver `knowledge-base/README.md`) |

## Protocolo de início de sessão

1. Ler `AGENTS.md`/`CLAUDE.md` e `hardware/engineering/STATE.md`.
2. Confirmar com o usuário o modo e a placa se o pedido for ambíguo.
3. Carregar o workflow do modo.

## Protocolo de fim de sessão (handoff)

Atualizar `STATE.md`: o que mudou (arquivos, commit), evidências geradas, gate e
estado, pendências, próximo passo. Decisões novas vão para a fonte oficial de
decisões. Lição só vira regra permanente após revisão (ver knowledge base).

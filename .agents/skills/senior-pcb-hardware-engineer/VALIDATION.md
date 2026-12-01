# Relatório de validação — v2.1 e v2.0 (01/12/2026)

## v2.1: o que muda e o que foi medido

Quatro frentes, sem novos agentes, skills ou referências.

| Frente | Antes | v2.1 | Evidência |
|---|---|---|---|
| Restore de checkpoint | só `make` testado | restore exercitado numa placa descartável: componente movido, 25 trilhas e 6 vias removidas, polígono e regra criados; depois do restore `compare_board_state.py` dá **idêntico** (componentes, pads, trilhas, vias, polígonos, texto, 3D, membros de cada rede) e as 35 regras voltam iguais | MEAS |
| Armadilhas do restore | — | age no projeto **em foco** (sem caminho) e o foco muda depois; o checkpoint copia a pasta inteira do projeto (corrige o registro do DR5, que dizia o contrário) | MEAS |
| Edição simultânea | — | trava nativa do eda-agent (`app_document_owners`, solta após 10 min) mais `guard_board.py verify` a cada lote; não cobre edição manual no Altium | MEAS |
| Captura | 5 respostas, paginação manual, mil por padrão, sem pads soltos/polígonos/travas | `pcb_save_board_text` em uma chamada: unidade em cada valor, contagem conferida contra `pcb_get_board_statistics` (5 de 5 na cabeça v2), pads soltos, travas, cobre derramado com furos, hash do arquivo; `altium_json` deixou de assumir mil | MEAS |
| Conectividade | hash pino→rede | seis verdictos separados em `connectivity_report.py`; corte de trilha com o mesmo hash dá `physical: failed` | MEAS |
| PW-001/002 | rede inteira numa largura, vias em paralelo, pescoço ≤ 1 mm isento | rede resistiva do cobre: corrente por trilha e por via, queda, dissipação, conector; pescoço avaliado | CALC, testes à mão |

Na cabeça v2 (placa real, só leitura; hash do `.PcbDoc` `698bbee6…` igual antes e depois):
físico, esquemático×PCB (446 pinos), não roteados, curtos e polígonos `passed`;
lógico `passed` contra o snapshot do DR5 (hash `dc4e5e3e…`). Uma primeira
versão acusou um curto falso (pads ovais tratados como retângulo de canto vivo);
corrigida com pads como retângulos arredondados e coberta por teste.

Limites da v2.1: pours são nós ideais no PW; espessura da parede da via
(20 µm) e espaçamento de camadas são suposições até a fabricante confirmar;
as correntes de carga são declaradas, não simuladas; 70 testes OK.

## O que a v2.0 muda

A v1 criou o harness: Lead, gates, perfis, workflows e scripts. A v2.0 liga
esse harness ao eda-agent já instalado, sem trocá-lo nem duplicá-lo, e
acrescenta só o que ele não mede.

| Item | v1 | v2.0 |
|---|---|---|
| Ponte MCP → scripts | não havia (só via KiCad/Gerber) | `altium_to_neutral.py` (respostas reais do eda-agent → JSON neutro) |
| Regras de layout além do `pcb_layout_audit` | — | `check_layout_rules.py`: 12 regras com ID, limiar e confiança ([layout-rules.md](references/layout-rules.md)) |
| Escolha entre alternativas | tabela manual | `compare_layouts.py` (legal → pares críticos → HPWL → grade; empate mantém) |
| Netlist preservada em edição | `compare_netlists.py` (só arquivos) | `connectivity_snapshot.py` (hash, contratos de pino, diff); `compare_netlists` lê o JSON neutro |
| Workflow de escrita | passos genéricos | `layout-iteration-loop.md` com exemplo medido |
| Ferramentas Altium testadas ao vivo | 0 escritas | 13 operações T (leitura e escrita) e 10 armadilhas documentadas |
| Créditos de terceiros | — | `THIRD_PARTY_NOTICES.md` (5 MIT, 1 CC BY 4.0) |

Nenhum servidor MCP, pacote ou dependência foi instalado. O eda-agent, o venv,
as configurações globais e as outras skills continuam como estavam.

## Fontes analisadas e decisão

| Repositório | Usado | Descartado (motivo) |
|---|---|---|
| pcb-layout-skill | regras de bloco, elo mais fraco, auditoria pós-rota | fluxo KiCad (o backend é o Altium) |
| altium-claude-skills | plano no desenho antes do PcbDoc, abertura de conector, passivos junto ao dono | servidor `altium-mcp` (disputa o slot de script com o eda-agent) |
| hardware-agency-agents | formato do achado (mecanismo, como fechar, severidade Q) | agentes genéricos (já há 13 especializados) |
| kicad-happy | IDs e limiares de desacoplamento/EP, rótulos de confiança | analisadores KiCad (sem placa KiCad ativa) |
| Electronics_AI | snapshot com hash, comparação lexicográfica, serigrafia IPC | o próprio servidor (é um fork do eda-agent: duplicaria) |
| AI-PCB-layout | tabela elétrica, modos A/B/C, gates por bloco | documentos longos de método (condensados) |

## Verificações executadas

| Verificação | Resultado | Classe |
|---|---|---|
| `python -I tests/test_scripts.py` | 51 testes OK (eram 43) | MEAS |
| `scripts/validate_skill.py .` | 0 erros, 0 avisos | MEAS |
| Nomes de ferramenta citados × catálogo de 732 | todos existem (os 3 "desconhecidos" são famílias `pcb_get_*`, `pcb_calc_*`, `design_session_*`) | MEAS |
| Laço completo numa placa descartável (`sandbox.PcbDoc`, 11 peças, 24 trilhas com defeitos semeados) | ver tabela abaixo | MEAS (CAD) |

### Laço ao vivo (Altium 26.12.2.9, eda-agent 0.8.3)

| Medida | Antes | Depois da correção | Depois da correção da regressão |
|---|---|---|---|
| `check_layout_rules` erros / avisos | 7 / 12 | 4 / 4 (os 4 erros são do keep-out de teste) | 4 / 4 |
| BR-01 C3→U2.5 | 11,5 mm | 0,3 mm | 0,3 mm |
| Laço C3/U2 (`loop_audit`) | 23207 mil², 9,87 nH | 6160 mil², 4,15 nH | igual |
| VIN para 1 A (PW-001) | 0,61 A (erro) | 2,42 A | 2,42 A + 2 pescoços (PW-002) |
| DRC clearance (`pcb_layout_audit`) | 19 | **26** (regressão) | 20 |
| `pad_entry` high | 3 | 5 (`wider_than_pad`) | 3 |
| Hash de conectividade | — | igual | igual |
| `compare_layouts` | — | `adopt_candidate` (pares críticos 13,2→2,9 mm) | — |

`pcb_tidy_tracks` em dry-run: FB+SCL de 799 para 412 mil. `pcb_plan_placement`
em dry-run: plano ILLEGAL (sobreposições 3→6, HPWL +13 %), não aplicado.
`pcb_render_svg`: gerado. Placa e biblioteca descartáveis salvas e fechadas no
scratchpad; os projetos reais abertos (NEXO, nexo-cabeca-altium,
nexo-cabeca-layout-novo) não foram tocados.

## Limitações reais

1. ~~Restaurar checkpoint não exercitado~~: feito na v2.1.
2. ~~Captura manual~~: v2.1 captura num arquivo só (`capture_board.py`).
3. ~~Pours fora do JSON neutro~~: v2.1 traz o cobre derramado.
4. **Pads**: retângulos arredondados; octogonais e custom contam como retângulo.
5. ~~Capacidade por via fixa~~: v2.1 calcula pela parede e pela corrente do ramo.
6. **DC-*** e o classificador de desacoplamento do `pcb_plan_placement` são
   heurísticos (o placer chamou R2 e D1 de desacopladores).
7. Residual do sandbox: DRC final 20 contra 19 iniciais. O V3V3 refeito com
   8 mil passa rente à coluna de pads do U1, trajeto que já era defeituoso.
8. Pendências da v1 continuam: revisões IPC, Eurocircuits e descoberta no Codex.

## Backlog (ordem sugerida)

1. ~~Auditoria DR5 da cabeça v2~~: feita em 01/12/2026
   (`hardware/engineering/boards/cabeca/audits/2026-12-01-DR5.md`). Ela mostrou
   que `analyze_routing.py` aplica `min_annular_ring_mm` (limite de pad PTH)
   a vias. Com isso, a via mínima do próprio perfil JLC (0,15/0,25) gera erro.
   É preciso separar `min_via_annular_ring_mm` no perfil e no script.
2. ~~Restore~~ e 3. ~~polígonos na captura~~: feitos na v2.1.
4. Octogonal e custom nos contornos de pad; resistência de espalhamento nos
   polígonos (hoje nós ideais).
5. Confirmar com a fabricante a espessura de cobre na parede da via e
   calibrar com IPC-2152.
5b. Corpos 3D e courtyards fora do dump: pedir `pcb_get_components` quando o
   placement exigir.
6. Itens 4–8 do backlog da v1 (pontas soltas, Eurocircuits, Codex, base de
   conhecimento, pesos do score).

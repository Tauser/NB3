# Estado do hardware — ler primeiro

Atualizado em 01/12/2026. Fonte detalhada: seção "Etapa 6" de
`docs/ROADMAP.md`; decisões: tabela de `docs/README.md` (D-031 a D-044).

## Placas

| Placa | Arquivo vigente | Situação |
|---|---|---|
| Cabeça (cérebro, 50 x 50 mm, 4 camadas) | `hardware/Altium/nexo-cabeca-layout-novo/nexo-cabeca-layout-novo-v2.PcbDoc` + `nexo-cabeca-n16r8.SchDoc` (D-038, D-040, D-041) | roteada; DRC 0 e ERC sem erros com o projeto aberto (9 avisos); sem fabricação pedida |
| Base (energia, servos, alto-falante) | `hardware/KiCad/placa-mae` (v0.3, D-031/D-032/D-034) | layout v0 com ligações em aberto; não migrada para o Altium |
| Portas (USB-C de carga) | `hardware/KiCad` | 100 % roteada no v0 |

A `nexo-cabeca-layout-novo.PcbDoc` (sem `-v2`) é a versão anterior, mantida
para comparação.

## Gate atual (cabeça v2)

DR5 auditada em 01/12/2026 (`boards/cabeca/audits/2026-12-01-DR5.md`). O P1
(R13 colidindo com o J5) foi corrigido: o R13 foi para a face inferior. Ficam
7 P2. Gerber, CPL e BOM não exportados (itens NV).
Classes de evidência abaixo como na skill.

## Pendências da cabeça (do ROADMAP)

- R13 agora fica na face inferior em (114,30; 89,00) mm (DR5-01 corrigido).
  A BOM e o CPL precisam levar o R13 nessa face.
- 5 vias de 0,30 mm no pad térmico do U4, sem preenchimento (DR5-05). O furo
  de 0,07 mm do U4.21 não existe mais na v2 (menor furo 0,15 mm).
- Sem fiduciais, sem nome/revisão na serigrafia, 18 peças sem courtyard,
  regras de DRC não aprovadas (DR5-02, -06, -07, -08).
- Vias de 0,15 mm a menos de 0,2 mm de trilhas nas faces externas; 375 vias
  de 0,15/0,25 mm no mínimo da JLC, com custo extra (CALC, a confirmar com o
  fabricante: PEND).
- Pads de 0,2 mm do BMM150 pedem ENIG; vias em pad pedem preenchimento e
  tampa (PEND, decisão de fabricação do usuário).
- Serigrafia: texto de 0,72 mm e linhas de 0,12 mm abaixo de 1,0 / 0,15 mm.
- Mapa de pinos da cabeça no firmware (`firmware/main/board/config.h`).
- Tela ainda indefinida (conector e backlight).

## Próximo passo sugerido

Decisões de fabricação com a JLC (vias
0,15/0,25, POFV, ENIG) e, com autorização, correções de serigrafia, fiduciais
e courtyards. Por fim, export e `validate_manufacturing` para a DR6.

## Histórico de sessões

- 01/12/2026: criado o harness `senior-pcb-hardware-engineer`
  (`.agents/skills/`), `AGENTS.md` e esta pasta. Nenhum arquivo de placa
  alterado.
- 01/12/2026: skill v2.0 (D-043). Laço de iteração
  (`workflows/layout-iteration-loop.md`) validado numa placa descartável no
  Altium 26.12.2.9 (scratchpad, já fechada). A auditoria DR5 da cabeça deve
  começar pela captura neutra + `check_layout_rules.py` + `pcb_layout_audit`.
  Nenhum arquivo de placa real alterado.
- 01/12/2026: auditoria DR5 da cabeça v2 (`AUDIT_ONLY`). Captura completa via
  `rows_read` (511 pads; `pcb_get_pad_properties` corta em 500), harness e
  auditorias nativas. Resultado Bloqueado. Hashes do PcbDoc, SchDoc, PrjPcb e
  PcbLib iguais antes e depois.
- 01/12/2026: DR5-01 corrigido na v2 (R13 movido para a face inferior; DRC 0,
  sobreposições 0, conectividade igual). Backup em
  `boards/cabeca/evidence/2026-12-01-dr5/backup/`. O checkpoint do eda-agent
  salvou os documentos abertos do projeto: o `nexo-cabeca-n16r8.SchDoc` mudou
  de hash (887f… → 4283…) sem edição desta sessão. Conferir no Altium.
- 01/12/2026: skill v2.1 (D-044). Restore de checkpoint testado e provado na placa
  descartável; captura, conectividade (6 verdictos) e PW refeitos. A cabeça v2 foi só
  lida: hash do `.PcbDoc` `698bbee6…` igual, conectividade `passed` nos seis. O PW rodou
  com correntes de exemplo (`evidence/2026-12-01-v21/`): falta o orçamento real.


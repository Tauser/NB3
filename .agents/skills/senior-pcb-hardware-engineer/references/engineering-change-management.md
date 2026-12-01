# Gerenciamento de mudanças de engenharia

## Fluxo

1. **ECR** (pedido): o que mudar e por quê, quem pediu, urgência.
2. Análise de impacto: elétrico, mecânico, firmware, comercial (custo, estoque),
   fabricação, documentação, gates afetados.
3. **ECO** (ordem): decisão, arquivos, componentes, redes afetadas, evidências,
   aprovação. Template `templates/eco.md`.
4. Implementação (com backup/checkpoint) e verificação.
5. Fechamento: resultado, gates refeitos, revisão incrementada quando a mudança
   afeta o que vai para a fábrica.

## O que exige ECO

Qualquer mudança após um baseline aprovado: troca de componente aprovado ou de
fornecedor, mudança de pinagem, nova rede, mudança de stackup/regra, contorno,
furo, conector, BOM, footprint aprovado.

## Registros mantidos no projeto

Histórico de alterações; componentes e fornecedores aprovados; problemas
conhecidos; relatórios de auditoria; aprovações de release. Uma fonte por
categoria (ver `project-memory.md`).

## Altium

Mudança de esquemático chega à PCB por **ECO do Altium** (`proj_sync_pcb` →
revisar a lista de ações → executar). Nunca editar a PCB para "acompanhar" o
esquemático à mão, nem o contrário.

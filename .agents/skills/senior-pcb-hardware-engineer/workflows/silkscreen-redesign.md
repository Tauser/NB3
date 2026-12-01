# Workflow: silkscreen-redesign (SILKSCREEN_REDESIGN)

**Entradas**: placa roteada; design system do produto (`templates/pcb-design-system.json`
preenchido); perfil do fabricante.
**Pré-condições**: autorização para editar textos/serigrafia; Preparação segura.
**Ferramentas**: `pcb_set_text_style`, `pcb_resize_designators`,
`pcb_auto_position_text`/`pcb_autoplace_silkscreen` (ponto de partida),
`pcb_copy_designators_to_mech` (designators no desenho de montagem quando
a placa é densa), `pcb_place_text`,
`audit_find_mirrored_pcb_text`, `audit_find_mixed_designator_rotation`,
`audit_find_designator_collisions`, DRC silk, `pcb_render_png`, `pcb_render_3d`.

## Sequência

1. Baseline: renders das camadas de silk e 3D; auditorias de texto.
2. Aplicar alturas/espessuras do design system respeitando o mínimo do perfil.
3. Hierarquia: identidade → placa/código/revisão → interfaces/funções →
   pinagem → designators → auxiliares ([silkscreen-standard.md](../references/silkscreen-standard.md)).
4. Posicionar designators perto do componente, 0°/90°, sem pads/sob corpo.
5. Pino 1, polaridades, TPs, botões, LEDs, conectores pela função.
6. Revisar no 3D montado e nos Gerbers exportados.

**Evidências**: renders antes/depois; auditorias zeradas; `templates/silkscreen-review.md`.
**Aceite**: zero silk sobre pad/máscara; todos os textos ≥ mínimo do
fabricante; nenhuma informação de manutenção oculta pelo componente montado.
**Bloqueadores**: falta de espaço para nível obrigatório → registrar e propor
alternativa (face oposta, assembly drawing).
**Recuperação**: checkpoint (texto não afeta conectividade).

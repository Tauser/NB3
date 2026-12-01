# Padrão de serigrafia (DR5)

Serigrafia automática nunca é aceita sem revisão manual.

## Hierarquia e metas iniciais (configuráveis no design system)

| Nível | Conteúdo | Altura | Espessura |
|---|---|---|---|
| 1 | Identidade do produto / marca | 2,5–4,0 mm | 0,15–0,20 mm (ou proporcional em TrueType) |
| 2 | Identificação da placa (nome, código) | 1,5–2,0 mm | 0,15–0,20 mm |
| 3 | Revisão | 1,0–1,5 mm | 0,15 mm |
| 4 | Interfaces e funções | 1,0–1,5 mm | 0,15 mm |
| 5 | Designators | ~1,0 mm quando viável | 0,15 mm |
| 6 | Pinagem e auxiliares | 0,8–1,2 mm | 0,15 mm |

**Referência de projeto (IPC-7351, via Electronics_AI):** designator de
1,0–1,27 mm (piso de 0,80 mm em área densa), traço de 0,15–0,18 mm, relação
traço:altura ≥ 1:10, ≥ 0,20 mm de folga até pad. Sem espaço: levar
designators ao desenho de montagem (`pcb_copy_designators_to_mech`).

**Limites dos fabricantes (consultados 2026-12-01):** JLCPCB linha ≥0,15 mm,
altura ≥1,0 mm, relação 1:6, pad-silk ≥0,15 mm; PCBWay linha ≥0,15 mm, altura
≥0,8 mm, relação 1:5. Textos abaixo da altura mínima do fabricante escolhido são
proibidos; os níveis 5–6 sobem para o mínimo do perfil.

## Identificar

Conectores **pela função** (não só `J3`), tensões, GND, pino 1, polaridade,
orientação, botões e LEDs pela função, debug/programação, pontos de teste com
o sinal, fusíveis, jumpers, configurações relevantes (endereço, modo de boot).
Pinagem visível em conectores quando houver espaço.

## Evitar

Texto sobre pads ou cortado pela máscara; sobreposições; texto ilegível;
ambiguidades; texto desnecessário; orientações inconsistentes (usar só 0° e 90°,
leitura de baixo e da direita); designators longe do componente; informação
importante escondida sob componente quando necessária para manutenção (usar
contorno + designator fora do corpo); logos sobre áreas funcionais; marcas
regulatórias não autorizadas.

## Revisão

1. No CAD: `audit_find_mirrored_pcb_text`, `audit_find_mixed_designator_rotation`,
   `audit_find_designator_collisions`, DRC de silk-to-pad e silk-to-silk.
2. No 3D com componentes montados (`pcb_render_3d`): o que ainda é legível.
3. Nos Gerbers exportados (visualizador): o que realmente será impresso.
Registrar em `templates/silkscreen-review.md`.

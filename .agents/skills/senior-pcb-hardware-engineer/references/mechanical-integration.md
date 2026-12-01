# Integração mecânica (DR3)

## Contorno da placa

Avaliar: geometria e dimensões vs carcaça; raios dos cantos (cantos vivos
concentram tensão e lascam; raio ≥ fresa do fabricante); furos de montagem
(diâmetro para o parafuso + folga, keepout de cobre/componentes para a cabeça do
parafuso e arruela, plated vs NPTH, ligação ao GND/chassi decidida
eletricamente); standoffs e fixadores; altura máxima por face; regiões de
exclusão da carcaça; resistência mecânica (pontes finas, recortes perto de
conectores).

Não alterar contorno, furos ou interfaces fixadas mecanicamente sem
autorização. Geometria decorativa que prejudique fabricação (recortes internos
pequenos, ilhas finas) é rejeitada.

## Interfaces e acesso

- Conectores externos alinhados às aberturas, com tolerância da carcaça e do
  posicionamento (± fabricante + montagem).
- Espaço para cabo e **raio de curvatura** (FPC: raio mínimo do fabricante do
  cabo; não dobrar na região de reforço).
- Acesso às travas de FPC/ZIF com a placa montada; inserção/remoção de cartão;
  botões alcançáveis; pontos de teste acessíveis com a carcaça aberta.
- Esforço em conectores: USB e conectores de cabo com fixação mecânica (furos
  de ancoragem THT ou carcaça suportando); evitar conector SMD sozinho na borda
  recebendo força.
- Área de antena: keepout de cobre e de partes metálicas conforme o fabricante do
  módulo; carcaça plástica no campo próximo.

## Co-design 3D

- Modelos STEP de todos os componentes altos e de interface; os ausentes são
  **limitação registrada** da verificação.
- Executar 3D clearance (Altium Component Clearance / `pcb_check_placement_collision`)
  e exportar STEP da placa (`proj_export_step`) para o CAD mecânico.
- Verificar: colisões, encaixes, alinhamento, cabos, montagem/desmontagem,
  flexão (placa grande com poucos apoios), dissipação e ventilação.

## Saída

`templates/mechanical-review.md` preenchido, com lista do que foi conferido em
3D (`INSP`) e do que depende de protótipo (`PEND`).

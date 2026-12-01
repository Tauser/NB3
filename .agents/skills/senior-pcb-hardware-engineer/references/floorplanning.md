# Floorplanning (DR3)

## Auditoria do posicionamento existente (baseline)

Antes de mover ou rotear, registrar: coordenadas e rotações
(`pcb_get_components` / `pcb_export_coordinates`, ou PnP CSV com
`scripts/analyze_placement.py`); blocos funcionais identificáveis; ratsnest e
cruzamentos; componentes críticos e fixos; conectores; regras, rooms, keepouts;
corredores disponíveis; congestionamentos; caminho da alimentação; loops de
corrente; caminhos de retorno; distribuição térmica; acessibilidade; colisões.
Salvar em `templates/layout-audit.md`.

## Regiões funcionais

Dividir a placa em regiões, por exemplo: entrada de alimentação, gerenciamento
de energia, processador, memória, RF, comunicação, sensores, áudio, controle de
motores, proteção, debug, interfaces externas.

Para cada região: componentes, área estimada (soma de courtyards × fator de
roteamento 1,5–2,5 conforme densidade), restrições (keepout RF, distância de
fonte chaveada, borda para conector) e vizinhos desejados/proibidos.

## Fluxos

1. **Energia**: entrada → proteção → conversores → cargas, em sentido único, sem
   o hot loop de potência atravessar a região analógica/RF.
2. **Sinais**: interfaces externas na borda, com proteção ESD junto ao conector;
   o MCU no centro de gravidade das conexões; memória/flash colada ao MCU.
3. **Retorno**: GND contínuo sob cada caminho; nenhum fluxo crítico atravessa
   fenda de plano.

## Regras

- Componentes fixos mecanicamente (conectores de carcaça, botões, LEDs de
  painel, antena, furos) entram primeiro e são **travados**.
- Não posicionar por "espaço que sobrou". Se a região não cabe, revisar
  particionamento, encapsulamento, número de camadas ou face — e registrar.
- Usar rooms (`pcb_create_room`) para materializar as regiões quando o CAD
  permitir.

Saída: `templates/floorplanning.md` com croqui das regiões e justificativa.

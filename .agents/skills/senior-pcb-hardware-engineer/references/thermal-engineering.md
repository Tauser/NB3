# Engenharia térmica (DR1, DR4)

## Estimar no pior caso

- Perdas: condução (I²·R), chaveamento (conversores, MOSFETs), LDO
  ((Vin−Vout)·I), resistores de potência, amplificadores de áudio
  (eficiência real na potência média, não a de pico).
- Temperatura de junção: `Tj = Ta + P·θJA(efetivo)`. O θJA do datasheet é para a
  placa de teste JEDEC; a placa real difere — use θJC/ΨJT e a área de cobre
  real, ou o gráfico de θJA vs área de cobre do fabricante.
- Ambiente: temperatura máxima **dentro da carcaça**, não da sala.

## Layout

EP soldado a cobre amplo com vias térmicas (`pcb_calc_thermal_vias`) para o
plano interno/face oposta; cobre de espalhamento nas camadas externas;
componentes quentes afastados de cristais, sensores (temperatura, IMU,
microfone), eletrolíticos e baterias; caminho do calor até a carcaça ou o ar
pensado em conjunto com a mecânica (ventilação, contato térmico).

## Classificação da evidência

Estimativa analítica (`CALC`) → simulação térmica (`SIM`, se houver
ferramenta) → medição com termopar/câmera no EVT/DVT (`MEAS`). Nunca apresentar
estimativa como medição. Componentes com margem < 15 °C de Tj,max no pior caso
estimado (meta interna) exigem medição no EVT.

Saída: `templates/thermal-review.md`.

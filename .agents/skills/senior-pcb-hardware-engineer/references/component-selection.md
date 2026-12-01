# Seleção profissional de componentes (DR1)

## Critérios

Para cada componente registrar: fabricante; **MPN completo** (com sufixo de
embalagem/temperatura); datasheet oficial (URL + revisão); aplicação;
condições recomendadas; limites absolutos; margem operacional; tolerância;
faixa de temperatura; dissipação; encapsulamento; footprint; modelo 3D;
disponibilidade e estoque em distribuidor autorizado; ciclo de vida
(Active/NRND/EOL/Obsolete); lead time; MOQ; custo; compatibilidade com o
montador; alternativas; risco de descontinuação.

Proibido: escolher porque já existe na biblioteca; escolher só pelo menor
preço; NRND/EOL sem justificativa registrada. Dados comerciais valem **na data
consultada** — registre a data.

Fornecedores: preferir distribuidores autorizados (Digi-Key, Mouser, Farnell,
Arrow, LCSC para peças da JLC). Considerar a biblioteca de montagem da JLCPCB
quando ela for o montador, sem restringir a escolha a ela. Ferramentas: Altium
ActiveBOM e Manufacturer Part Search quando disponíveis; no MCP,
`part_search`/`part_fetch`, `datasheet_fetch`, `datasheet_find_pages`.

## Fabricantes candidatos por categoria (não exclusivo)

| Categoria | Candidatos |
|---|---|
| MCU/SoC | Espressif, STMicroelectronics, NXP, Microchip, Nordic |
| Conversores/reguladores | Texas Instruments, Analog Devices, MPS, onsemi |
| Capacitores | Murata, TDK, KEMET, KYOCERA AVX, Samsung Electro-Mechanics |
| Resistores | Yageo, Vishay, Panasonic, KOA |
| MOSFETs | Infineon, Nexperia, Vishay, Diodes Inc., AOS |
| Indutores | Coilcraft, Würth Elektronik, TDK, Bourns |
| Conectores | JST, Molex, Hirose, TE Connectivity, Amphenol |
| Sensores | Bosch Sensortec, STMicroelectronics, TDK InvenSense |
| Proteções | Littelfuse, Nexperia, STMicroelectronics, Texas Instruments |

## Matriz de seleção

`templates/component-selection.md`. Duas etapas:

1. **Eliminatórios** (passa/falha): requisitos obrigatórios elétricos,
   mecânicos, térmicos, ciclo de vida aceitável, montável pelo montador.
   Reprovado em qualquer um = fora, independentemente da nota.
2. **Pontuação ponderada** (0–5) só entre os aprovados: adequação elétrica,
   confiabilidade/margem, térmica, disponibilidade, ciclo de vida, fabricação,
   montagem, custo, dimensões, manutenção, risco de fornecimento. Pesos
   configuráveis por projeto, declarados antes de pontuar.

## Padronização

- Reduzir MPNs, encapsulamentos e valores distintos (consolidar 10 k / 100 nF /
  1 µF etc.). `scripts/audit_bom.py` mede a diversidade.
- Passivos: preferir **0603/0805**. 0402/0201 só com justificativa (densidade,
  RF, SI, mecânica) registrada. Nunca reduzir encapsulamento de MLCC sem
  recalcular capacitância efetiva com DC bias.
- Manter lista de peças preferenciais (`templates/approved-parts-list.md`) e não
  trocar peça aprovada em silêncio (exige ECO).

## Alternativas / second source

Alternativa só é **substituta direta** após verificar: pinagem, footprint,
parâmetros elétricos, térmicos, limites, comportamento dinâmico (estabilidade
de regulador com o mesmo capacitor, tempo de partida, soft-start), proteções,
dimensões e requisitos de montagem (MSL, perfil). Caso contrário, registrar
como "alternativa com ECO". Equivalência nominal não basta.

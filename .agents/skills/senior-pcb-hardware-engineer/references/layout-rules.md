# Regras determinísticas de layout (IDs e limiares)

Executadas por `scripts/check_layout_rules.py` sobre o JSON neutro. Exemplo de
arquivo de regras: [../templates/layout-rules.example.json](../templates/layout-rules.example.json).
Cada achado traz `rule` e `confidence`: **deterministic** (geometria medida),
**heuristic** (o pino/papel foi inferido; confirmar por inspeção) ou
**datasheet** (limiar vindo do datasheet, citado no arquivo de regras).

| ID | O que mede | Padrão | Severidade | Origem |
|---|---|---|---|---|
| PW-001 | Cada trilha e cada trecho de furo de via na **corrente que realmente passa por ele**, achada resolvendo a rede resistiva do cobre da net entre `source` e `loads` (vias dividem pela posição e resistência, não igualmente). Capacidade IPC-2221 (furo da via: área da parede) | ΔT 10 °C, 1 oz externa / `copper_inner_oz` interna, parede 20 µm | erro se I > capacidade; aviso acima de 80 % | cálculo à mão nos testes |
| PW-002 | Estreitamento (largura < 80 % da vizinha com corrente) avaliado como qualquer trecho, **sem crédito por comprimento curto** | idem | pela utilização: erro > 100 %, aviso > 80 %, senão info | validação ao vivo |
| PW-003 | Queda de tensão no cobre por carga e potência dissipada | `max_drop_mv` do caminho | erro se acima do limite declarado | CALC |
| PW-004 | Corrente por pino de conector contra `rating_a_per_pin` (do datasheet) | regra do conector | erro > 100 %, aviso > 80 % | datasheet |
| PW-005 | O que não foi verificado: sem `source`/`loads`, carga sem caminho de cobre, soma das cargas ≠ `current_a`, polígonos tratados como ideais | — | aviso/erro/info | — |
| BR-* | Distância borda a borda entre peças/pinos (`near` ≤ max, `apart` ≥ min) | do arquivo | do arquivo | pcb-layout-skill (B1–B24) |
| DC-001 | Capacitor longe do pino do CI no mesmo trilho | 5 mm aviso / 8 mm erro | — | kicad-happy |
| DC-002 | Trilho de CI sem capacitor a ≤ 10 mm | 10 mm | aviso | kicad-happy |
| DC-003 | Pad de GND do capacitor sem via de GND a ≤ 3 mm | 3 mm | aviso | kicad-happy |
| NS-001 | Cobre de rede ruidosa perto de rede sensível (mesma camada) | 0,5 mm | aviso | pcb-layout-skill |
| DT-001 | Comprimento roteado / árvore geradora mínima dos pads | > 3× | aviso | pcb-layout-skill |
| TP-001 | Vias em pad térmico/EP | ≥ 1 por 2 mm² (EP ≥ 4 mm² automático) | aviso | kicad-happy |
| VP-001 | Via dentro de pad SMD que não é térmico | — | aviso (preencher/tampar ou mover) | pcb-layout-skill |
| VG-001 | Borda de via a pad de outra rede | 0,2 mm | erro | pcb-layout-skill |
| KO-001 | Via/trilha dentro de keep-out declarado (carcaça de conector, antena) | — | erro | pcb-layout-skill |

Limites conhecidos: pads como retângulos alinhados aos eixos; pours fora do JSON
neutro (planos, ilhas e retorno ficam com o `pcb_layout_audit`); a capacidade
por via é um valor fixo e supõe vias em paralelo.

## Regras de bloco recomendadas (adaptadas)

Escreva só as que o circuito tem; cite o datasheet em `why`.

- Capacitor de entrada/saída de conversor: `near` do pino ≤ 1–2 mm (datasheet).
- Indutor de chaveado: `apart` de cristal, antena, microfone e FB ≥ 5 mm.
- TVS/ESD: `near` do conector ≤ 3 mm, antes de qualquer outra peça da linha.
- Cristal: `near` do MCU ≤ 5 mm; `apart` de borda e de switch node.
- Divisor de FB: `near` do pino FB; o lado de cima conecta no ponto de regulação (Kelvin).
- Conector: carcaça e área de mão como keep-out (KO-001); sentido da abertura
  para a borda (inspeção: a direção não aparece na bbox).

## Formato do achado

Todo achado de revisão (script, ferramenta ou inspeção) leva: **severidade**
(P0–P4 de [review-methodology.md](review-methodology.md); **Q** quando falta
evidência para decidir), **local** (designador/rede/coordenada), **evidência**
(classe CALC/SIM/INSP/MEAS), **mecanismo de risco** (por que falha), **impacto**,
**mudança recomendada** e **como fechar** (qual verificação mostra que foi
resolvido). Sem "como fechar" o achado não é acionável.

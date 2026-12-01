# Requisitos e arquitetura (DR0)

## Levantamento de requisitos

Antes de selecionar componente ou mexer em layout, preencher
`templates/design-requirements.md`. Cada requisito recebe:

- **Classe**: Obrigatório · Preferencial · Opcional · Desconhecido · Pendente de validação.
- **Fonte**: usuário, norma, datasheet, mecânica, firmware.
- **Verificação**: como será provado (CALC/SIM/INSP/MEAS) e em que gate.

Cobrir: finalidade; ambiente (temperatura, umidade, vibração, poeira,
manuseio); elétrica (fontes, tensões, correntes, autonomia); mecânica
(dimensões, altura, fixação, carcaça); interfaces (conectores, cabos,
protocolos, usuário); térmica; manutenção; restrições comerciais
(volume, custo-alvo, fornecedores, montador); regulatório; componentes
obrigatórios e mecanicamente fixos; margem de crescimento (GPIO, corrente,
área).

Requisito desconhecido fica `DESCONHECIDO` com dono e prazo. Nunca preencher com
valor "típico".

## Artefatos de arquitetura (`templates/hardware-architecture.md`)

1. Diagrama funcional em blocos com fronteiras de placa.
2. Particionamento: o que fica em cada placa/região e por quê (ruído,
   térmica, mecânica, custo).
3. Power tree: fonte → proteção → conversão → cargas, com tensão, corrente
   nominal/pico e eficiência em cada ramo.
4. Power budget (`templates/power-budget.md`, calculado por
   `scripts/estimate_power_budget.py`).
5. Mapa de interfaces e conectores (pinagem, nível lógico, corrente por pino,
   ESD, cabo).
6. Mapa de GPIO (ver [hardware-firmware.md](hardware-firmware.md)).
7. Sequenciamento de inicialização e desligamento; estratégia de reset.
8. Estratégia de proteção (entrada, interfaces externas, cargas indutivas).
9. Estratégia de testes e de recuperação de falhas (bootloader acessível,
   modo seguro, watchdog).

## Análise de alimentação

Determinar por trilho: tensão nominal e tolerância; corrente média, máxima,
transitória, de partida (inrush), de stall de motores; consumo em standby e
sleep; eficiência e dissipação de cada conversor; queda de tensão no caminho.

Avaliar cenários de falha: backfeeding (ex.: USB e bateria ao mesmo tempo,
I/O alimentando chip desligado), alimentação parcial, sequência errada,
brownout, inrush ao conectar, load transient (servo/motor/rádio), sobrecorrente,
sobretensão, polaridade invertida, curto na saída, conector solto ou
intermitente.

Para motores e servos, a corrente de stall de **todos** os atuadores
simultâneos é o pior caso do barramento, salvo limitação ativa documentada.

## Saída do DR0

Requisitos classificados, arquitetura com power tree e budget, riscos iniciais
(entrada do DFMEA), perfil de fabricação escolhido e classe IPC alvo. Checklist:
`checklists/dr0-requirements-architecture.md`.

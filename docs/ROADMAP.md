# Roadmap — NoiseBot v3

Etapas, prova de sucesso de cada uma e onde o projeto está. Atualizado a cada
entrega; a fonte da verdade do código é o git (`git log`), aqui fica o
andamento em linguagem de produto.

**Atualizado em:** 2026-11-17 — melhorias trazidas do StackChan v1.6.2, que
agora usa a mesma base (IDF 6.1 + xiaozhi v2.5.2). Tudo validado em host-tests
(47/47) e build; nada gravado na placa ainda.
- O patch do xiaozhi volta o Wi-Fi para power-save baixo quando abrir o canal
  de áudio falha (`366f47e`); antes, o rádio ficava em desempenho máximo até a
  próxima conversa. Falta ver na placa, derrubando a internet e clicando no
  BOOT ou falando a wake word.
- O aviso de rede diz por que caiu (`99868c0`, `eac091e`): "Sem Wi-Fi: o
  roteador recusou a senha", "sinal fraco demais", "rede não encontrada"...
  pelo motivo de desconexão do driver; com Wi-Fi e sem servidor, um teste de
  DNS e TCP até o servidor de OTA e o de conversa (task própria, a cada minuto
  enquanto durar) diz se é DNS ou servidor fora. No boot, uma causa clara que
  se repete é avisada uma vez. Falta ver na placa: senha errada, roteador
  desligado e internet cortada com o Wi-Fi de pé.
- Ferramenta MCP `self.network.status` (`eac091e`): sinal em dBm e qualidade,
  quedas desde o boot e a causa da última, e o último teste dos servidores;
  nunca espera o teste. Falta validar por voz ("como está o Wi-Fi?").
- Motion: o FAULT descarta também o plano que estava na fila (`a384df0`); antes
  um plano pedido logo antes do trip rodava depois do recover. O resto da
  ideia do StackChan (retomar do ângulo real) já era assim: o `Hold()` pré-carrega
  a posição lida e os planos partem dela.

**Antes, em 2026-11-14:** tela nova JD9853 2,01" na placa (D-028);
chegaram também o mic ICS-43434 (ligado e medido em 14/11: alcance de ~4 m
em quarto quieto) e o IMU BMI270, ligado e lendo eventos em 14/11.

**Antes, em 2026-11-04:** revisão da face e do comportamento (D-023)
entregue: etapas 0 a 5 no código e na placa, etapa 6 fechada com ressalvas
(abaixo). O áudio e o corte de fala seguem parados até a troca do mic.

**Revisão da face e do comportamento (02 a 04/11/2026):** o
[plano](PLANO-FACE-E-COMPORTAMENTO-2026-11-02.md) foi executado: slot de safety
isolado, galeria e poses de referência, compositor em três canais (atividade,
gesto, técnico), seis geradores e 15 receitas no lugar dos 15 arrays de
keyframes, bravo vermelho, ícones âmbar de rede e parada, e espera confirmada
pelo servidor. Situação por etapa nas entradas abaixo. **Etapa 6:** desempenho
medido e dentro da faixa; faces conferidas na tela física pelo dono; a leitura
e a espera com ferramenta lenta e rede ruim foram verificadas pelo dono na
placa (04/11), sem folha, contagem nem medição de tempo: o critério de 3
avaliadores não se cumpre (o projeto tem um só) e a ferramenta de leitura
fica pronta para uso futuro. Não entram:
novos movimentos de cabeça, rituais ou iniciativa.

**Etapa 0 da revisão da face:** o aviso facial de safety tem fonte própria no
árbitro (`NB_SOURCE_SAFETY`), então um lembrete não apaga mais a cara de tonto
da parada. O aviso segue durando 3 s; o aviso persistente fica para a etapa 5.
Validado em host-tests e build, e o firmware com o patch roda na placa em
conversa real. A validação na placa mudou de alvo: na etapa 5 o FAULT deixou de
mostrar a cara de tonto e passou a mostrar o ícone fixo de parada (canal T), que
não depende da expressão. Em 04/11, cortando a energia dos servos com um
lembrete marcado, o log mostrou `FAULT feedback_lost on pan` com os servos
soltos, e o dono viu o ícone aparecer e o lembrete ser exibido normalmente por
cima. Etapa 0 fechada. O slot `NB_SOURCE_SAFETY` ficou sem produtor.

**Etapa 1 da revisão da face (02/11):** linha de base e prova de STT/TTS na
placa, AEC desligado, 21 mensagens em 8 sessões sem estado preso. O STT chega
uma vez por turno e o Speaking começa até 50 ms depois dele; a espera real vai
do STT à primeira frase (0,76 a 2,18 s). Por isso o plano passa a encerrar a
espera na primeira frase, com atraso visual de 2,5 s. Render: 18,6 a 22,6 fps
desenhados, 0,9 a 2,7 ms médios por desenho, picos de até 57 ms na fala. Corte
de fala adiado (mic ruidoso e fim de fala curto, fora desta entrega). Falta:
ferramentas lentas e rede ruim ainda não medidas.

**Etapa 6, desempenho (03/11, commit 3caff94):** parado, 24,4 a 24,6 fps, 0,9 a
1,5 ms por desenho, CPU 80 a 82% ociosa (melhor que a linha de base). Em
conversa (3 janelas de 30 s com fala e balão): 19,8 a 22,8 fps, 4,4 a 6,7 ms
médios por desenho (linha de base: até 2,7 ms), picos de 40 a 74 ms (linha de
base: 57 ms), taskLVGL 23 a 27% e CPU ociosa 51 a 60%. O fps fica dentro da
faixa, mas o custo do desenho na fala subiu. Causas achadas: (1) o redesenho
juntava olhos, balão, mão e ícone numa caixa só, então o balão animado
repintava tudo entre ele e os olhos; agora cada parte é invalidada à parte;
(2) o olho em arco (feliz, dormindo) era 20 linhas grossas de ponta redonda
sobrepostas, 8 ms por desenho com o rosto feliz parado; agora é um `lv_draw_arc`.
Depois das duas: 21,7 a 23,1 fps, 1,9 a 2,3 ms médios, picos de 18 a 26 ms,
taskLVGL 15 a 17%, CPU ociosa 66 a 68%, numa conversa com ferramenta (clima).
O arco foi conferido na tela: igual ao de antes.

Teste de leitura (etapa 6): ferramenta pronta, não aplicada. Build de bancada
`-DNB3_FACE_QUIZ=1` (`face/face_quiz`) mostra as 13 faces sem legenda, 3
passagens em ordem aleatória, com o gabarito só no log;
`tools/face_reading_score.py` conta acertos, pares e confusões. Roteiro em
`docs/TESTE-LEITURA-FACES.md`. O projeto tem um avaliador só, então o critério
de 3 avaliadores não se aplica: o teste roda como autoverificação (um
avaliador que já conhece as faces, resultado mais otimista que o de um
estranho) e o limite fica registrado junto com o número. Em 03/11 o dono
conferiu todas as faces na tela física e não achou problema (verificação
visual, sem folha nem contagem; a versão de bancada segue sem ser gravada). A
espera com ferramenta lenta e rede ruim foi verificada pelo dono em 04/11, sem
medição registrada.

**Etapa 2 da revisão da face (02/11):** galeria reproduzível em
`tools/design/face_gallery/` (núcleo real, semente e relógio fixos; HTML com
referência gravada ao lado do atual, 5 olhares, canais A/G/T e banner) e poses
atuais gravadas como referência, protegidas por `test_face_gallery.py` (também
no CI). A medição das 75 combinações corrigiu o plano: as barras tocam os olhos
em excited e curious com olhar para baixo, e a mão em 17 combinações. Falta:
comparar com a tela física, altura real do banner e o teste de leitura com
avaliadores (etapa 6). O contrato dos canais em código é da etapa 3.

**Etapa 3 da revisão da face (02/11):** `nb_overlay` virou um compositor de
três canais pós-árbitro: as barras seguem a pessoa na escuta real (voz detectada
mais 500 ms, e 8 s de janela ao abrir o microfone; a primeira versão as deixava
abertas o tempo todo e foi trocada a pedido), gesto vem de sono, espera confirmada ou intenção vencedora, e
o canal técnico existe com precedência da parada segura. A âncora é mantida na
tela, o banner oculta o que cobre, barras e balão ganharam contorno preto de
1 px, e o sono chega à face pela transição do comportamento. Validado em
host-tests (37/37) e build. Falta ver na placa; ainda sem produtor para espera
confirmada nem ícones de rede e parada (etapa 5).

**Etapa 4 da revisão da face (02/11, 20ba55a):** os 15 arrays de keyframes e as
15 specs de `core/nb_avatar.c` deram lugar a seis geradores de pose
(presença, alegria, curiosidade, contrariedade, tristeza, sonolência) e 15
receitas escalares: família, intensidade, variante, olhar, antecipação, balanço,
tempos, piscar e movimento. A entrada (antecipação, pico, pose assentada) sai da
receita; nomes, enum público e durações ficam como eram. Saldo medido: a tabela
de dados caiu de 183 para 87 linhas de código (cerca de 1.350 números para
cerca de 450), mas o arquivo cresceu de 800 para 912 linhas, porque geradores,
tipos e o montador de entrada são código novo. Poses seguradas ficam a até 45
unidades de projeto da referência (teste por tolerância); dentro disso, excited
fica um pouco maior, confused um pouco menor e dizzy perde a alternância
vertical dos olhos. Validado em host-tests (38/38 + galeria) e build; falta ver
na placa e comparar lado a lado na galeria antes de aceitar a vivacidade.

**Etapa 5 da revisão da face, parte 1 (02/11):** bravo fica vermelho (olhos e borda) durante todo o tempo em que é a face exibida; o canal T ganhou ícones âmbar fixos no canto (rede: barras riscadas; parada: escudo com pausa), alimentados por `LinkMonitor` (NO_WIFI/NO_SERVER) e por `MotionService` (FAULT, por um sink na transição); a parada segura não chama mais tonto automaticamente, o aviso é o ícone persistente, com o som de antes. Validado em host-tests, build e na placa em 02/11 (vermelho do bravo, ícone de rede e ícone de parada, confirmados pelo usuário). 

**Etapa 5, parte 2 (02/11):** espera confirmada e balão na primeira frase, sem patch no upstream: o xiaozhi já chama `SetChatMessage("user")` no STT e `SetChatMessage("assistant")` em cada `tts sentence_start`, e o novo núcleo `core/nb_turn` (8 host-tests) segue o turno a partir disso. A mão de pensar aparece 2,5 s depois do STT sem frase; aos 20 s ela sai e o banner diz "Demorando para responder"; o balão só nasce na primeira frase ou com áudio audível, não mais na entrada em Speaking; STT repetido ou tardio não rearma; Idle, erro e fim de fala encerram o turno. Validado em host-tests e build, e visto na placa pelo dono em 04/11 (mão de espera e balão); a espera com a rede lenta ainda não foi medida.

**Faces no Estudo de Evolução (02/11):** a base visual passou a ser a prancha "Evolução": seis famílias em três níveis (sutil, expressivo, intenso), com a intensidade `a` de cada gerador como único controle da forma. Alegria vai de contente a feliz (arco grosso de pontas redondas) a carinhoso (dois corações no lugar dos olhos); sono vai de cansado (meio disco) a sonolento (laje baixa) e dormindo (arco fechado). Crescentes fundos passam a ser desenhados como arco grosso de pontas redondas. A matriz 6×3 sai dos geradores do firmware (`face_gallery/dump_levels.c`, página `gallery.html#evolucao`). O vermelho do bravo no nível intenso só aparece no mock: a cor no firmware é a etapa 5. Substitui a leitura do FACE 04 abaixo.

**Faces redesenhadas no FACE 04 (02/11):** a pedido do usuário, as formas passam a seguir a prancha FACE 04: feliz em arcos largos e finos, confuso com uma cápsula alta e uma meia-lua pequena, triste, envergonhado e sonolento em meias-luas de topo chato (envergonhado com bochechas), bravo mais largo e baixo, contente quase igual ao disponível. Carinhoso vira **dois corações no lugar dos olhos** (campo `heart` no olho, desenhado por `Painter::Eye`); os corações que subiam deixaram de ser desenhados. Dormindo continua sendo o arco fechado. Referência da galeria regravada. Bravo vermelho e os ícones de rede e parada ficam na etapa 5. Validado em host-tests, galeria e build; falta ver na placa.

**Corte de fala por pausa curta (02/11):** o fim do turno é decidido pelo servidor; o cliente (e o StackChan, que usa o xiaozhi v2.2.4 sem alteração nessa parte) não tem limite de silêncio. Experimento D-025 implementado, com 38/38 host-tests e build, ainda sem gravar na placa: falta medir se esconder pausas de até 700 ms evita o corte e quanto atrasa a resposta. Testada depois na placa, a ponte foi desligada (`228a368`) sem ganho claro.

**Medição do caminho de voz (02/11):** análise dos logs de 02/11 aponta três cortes distintos: descarte de 6 a 7 quadros na fila do encoder a cada "Nexo" (quase todo o pré-áudio), resposta do servidor ao próprio "Nexo" com o mic fechado em seguida, e fim de turno do servidor (mediana de 490 ms após o silêncio local, em 9 de 13 turnos); o ruído do mic agrava todos. Etapa 1 implementada: linha `Uplink:` por sessão (`core/nb_uplink_stats`, com host-test) e firmware de bancada com captura do PCM antes do AFE e dos pacotes Opus enviados (`voice/uplink_tap`, `tools/audio_capture.py`). Roteiro e critério em [AUDIO_VALIDATION.md](AUDIO_VALIDATION.md#medição-do-caminho-até-o-servidor).

**Resultado da medição (03/11, firmware de bancada, 17 turnos com fala, frases 1 a 6, 9 e 10 do roteiro):** fora do "Nexo", 0 quadros descartados no firmware e 0 no envio; o microfone fechou com a fala ainda em curso (próxima fala em até 0,2 s) em 9 dos 17 turnos, 5 deles sem pausa acima de 250 ms na fala, então o fim de turno do servidor não depende só de silêncio. Nos demais casos ele fechou até cerca de 1,7 s depois da última fala. Em ao menos 4 turnos o Whisper medium local transcreveu a frase inteira a partir do áudio enviado, e o servidor devolveu trecho ou texto errado; nenhum dos dois é prova de qual ASR o servidor usa. "Nexo, frase" colada perde a frase: o servidor responde ao "Nexo" e o turno fecha em cerca de 415 ms. Ruído em silêncio: -32 dBFS com chuva, caindo a -36 dBFS ao diminuir (a queda fica acima de 1 kHz); saturação quase toda na voz do próprio robô (159 de 13251 amostras dentro da escuta). DTX não atua (0 pacotes pequenos). Próximo: testar `CONFIG_SEND_WAKE_WORD_DATA=n`, comparar `asr_speed` e testar o modo `manual`; troca de mic perde prioridade até esses testes. Não medido: perda de UDP até o servidor.

**Ativação sem enviar o "Nexo" (03/11, só no firmware de bancada, 24 turnos, chuva menor, ruído em torno de -34 dBFS):** com `CONFIG_SEND_WAKE_WORD_DATA=n` o robô não respondeu ao nome em nenhuma das 7 ativações e esperou a fala (até 12 s sem fechar); a frase colada passou em 1 de 2 tentativas logo após a ativação (a outra teve pausa de cerca de 1,5 s). O "Nexo" passa a aparecer no texto e os 6 quadros descartados por ativação continuam. O fim de turno ficou por volta de 1,5 s após a última fala (de 0,6 a 2,1 s), então uma pausa dessa ordem encerra a frase. Cortes sem pausa: 2 de 24, contra 5 de 17 na rodada anterior, com frases e chuva diferentes; nas duas rodadas todos ocorreram em turnos de até cerca de 4 s, sem causa conhecida. A frase 9, em voz fraca, falhou 3 vezes seguidas no servidor com o Whisper local acertando. Adotada no firmware normal (D-026).

**`asr_speed` em Slow (03/11, firmware de bancada, 23 turnos):** o fechamento depois da última fala foi de cerca de 2,1 s em palavras curtas (cerca de 1,6 s em Standard) e de 1,2 a 1,4 s em frases longas; pausa de cerca de 1 s sobreviveu em 2 turnos e cortou em outros 2. A frase de voz fraca e a de capital saíram certas na primeira tentativa, mas com amostra pequena e ruído menor. Sem limite de duração observado: um turno de 28 s foi transcrito quase inteiro. Agente fica em Slow. Falta: um ou dois dias de uso normal para decidir se vale testar o modo `manual`; investigar um reinício da placa às 02:27, sem log, se voltar a ocorrer.

## Visão geral

| Etapa | Entrega | Prova de sucesso | Situação |
|---|---|---|---|
| 0 | xiaozhi em board customizada NB3 na Waveshare N32R16V | conversa em PT-BR agrada; wake word funciona | **concluída** |
| 1 | Firmware NB3 próprio: face, emoções, toque, LED | o robô "vive" e conversa | **concluída** |
| 2 | Vida própria: humor contínuo, estados comportamentais, personalidade e memória local mínima no microSD, com MCP | humor sobrevive ao IDLE; lembra de um fato depois de reiniciar; esquece quando pedido | **concluída**; durações do humor (item 2) em observação no uso |
| 3 | Arcos, energia, circadiano e iniciativa | reage com sequência e desfecho; desacelera à noite; toma iniciativa sem exagero | **implementada**; arcos validados, deslocamento da personalidade e consolidação em observação no uso |
| 4 | Servos SCS + `motion_safety` + ferramentas MCP de movimento (entrega própria) | olha e acena; safety corta com carga real | **feita com os servos soltos** (olha, acena, nega, segue o olhar, corta com a mão); falta calibrar com a cabeça montada |
| 5 | Agenda, timers e comportamentos offline como ferramentas do dispositivo | funciona sem nuvem para o que é local | **em andamento**: timers e lembretes feitos |
| 6 | Corpo/placa carrier com acústica tratada; CoreS3 se AEC fizer falta | só se necessário | não iniciada |

Legenda dos itens: **[x]** feito e validado · **[~]** feito, falta validar em
bancada · **[ ]** a fazer.

---

## Etapa 0 — xiaozhi na placa NB3 — concluída

**Objetivo:** provar que a mente em nuvem (xiaozhi.me) serve ao NB3 antes de
investir no corpo: conversa em PT-BR, latência aceitável e wake word.

**Prova de sucesso:** conversa em PT-BR agrada; wake word funciona. Atingida.

Entregue:

- [x] ESP-IDF 6.1 + xiaozhi-esp32 **v2.5.2** por tag fixa + patch, sem fork
  (`427db88`). `fetch_repos.py` baixa, aplica o patch e falha alto.
- [x] Board NB3: ST7789 2" (SPI2), INMP441 + MAX98357 em I2S duplex
  (39/40/41/42), LED onboard, flash octal 32 MB, PSRAM octal (`427db88`).
- [x] Wake word **"Jarvis"** no lugar de "你好小智" (`e6229ed`).
- [x] Ativação no xiaozhi.me, PT-BR e latência aprovados pelo usuário.
- [x] Atualização automática de firmware pelo servidor **desligada**
  (`CONFIG_FIRMWARE_AUTO_UPGRADE=n`, `2fbea76`): o servidor poderia gravar o
  xiaozhi original e apagar o NB3.
- [x] Diagnóstico do mic: ruído alto do lote de INMP441, dominado por grave
  abaixo de 150 Hz; isolado depois de descartar placa, firmware, pino,
  alimentação, fios, amplificador e ambiente (`50c32da`).
- [x] **Filtro passa-altas** de 150 Hz antes da saturação (`37e79cd`): no
  mesmo ambiente (TV + ventilador), piso de ruído −15,2 → **−22,7 dBFS** e
  amostras estouradas 81 → **3**. Wake word a ~1 m em ambiente ruidoso.

Em aberto (não bloqueia):

- [x] **Mic trocado pelo ICS-43434** (14/11), mesmos pinos e firmware (SEL
  no GND, slot esquerdo). Medido com o firmware de bancada, PCM antes do AFE:
  perto do PC, −34 dBFS em silêncio, igual com o furo vedado, o mic solto no
  ar, sem o USB do PC e com os servos sem energia; no outro quarto,
  **−43 dBFS** (−46 ponderado em A), com a queda toda entre 150 e 1000 Hz. O
  piso alto vinha das ventoinhas do PC (graves que fita e mão não barram),
  não do mic. Voz a 1 m: "Nexo" ~13–17 dB acima do piso, nível coerente com
  a sensibilidade do ICS-43434. Wake word e conversa ouvidas muito bem a 1,
  2 e ~4 m no quarto (antes, ~1 m). **Dúvida:** as medições da etapa 0 que
  culparam o lote de INMP441 foram feitas na mesma mesa, perto do PC; um
  INMP441 medido no outro quarto confirmaria ou derrubaria isso.
- [x] **Supressão de ruído WebRTC no AFE** (D-029, 14/11): ao lado do PC o
  servidor entendia mal; com o WebRTC, piso na faixa da voz −36 → −54 dBFS,
  voz −1 a −3 dB, e a conversa passou a ser entendida de primeira. Falta
  observar no uso: alcance do "Nexo" com a supressão (só testado a ~2 m) e
  uma escuta que ficou 68 s aberta quase sem fala na gravação de teste.

---

## Etapa 1 — corpo vivo: face, emoções, toque, LED — concluída

**Objetivo:** o NB3 dono do próprio boot e da tela, com o xiaozhi como peça;
a face reage à conversa, ao estado do aparelho e ao toque.

**Prova de sucesso:** o robô "vive" (anima sozinho, reage) e conversa.
Atingida: face animada, reação a conversa, estado, toque e LEDs, validados
em bancada.

### Arquitetura

- [x] **Projeto próprio** em `firmware/` com o xiaozhi como componente
  (`2fbea76`): `main.cpp` mínimo, Kconfig do xiaozhi por `rsource`,
  manifesto espelhado e conferido pelo `fetch_repos.py`, patch de 13 linhas.
- [x] **Árbitro de expressões** (`core/nb_arbiter`, `10b9beb`): fontes
  (estado, emoção, comando MCP, toque, reflexo) propõem com prioridade,
  validade e marcação de transitório; IDLE limpa o transitório. Prioridades
  num lugar só (`behavior/expression_arbiter.h`).
- [x] **Ganchos sem patch:** emoção por `Display::SetEmotion()`, estado por
  `Led::OnStateChanged()` (`7cc0970`).

### Face

- [x] **A tela é do NB3** (`a359156`): o layout do xiaozhi não é criado; as
  chamadas de UI dele são interceptadas.
- [x] **Avatar do NoiseBot 2** portado (`core/nb_avatar`, `7a53497`): olhos
  em cápsula, 12 animações por keyframes, piscar, olhar com mola e
  coreografia do IDLE; renderer em LVGL com a geometria do NB2. Validado
  visualmente pelo usuário ("ficou bom").
- [x] Vocabulário de expressões do NB3 (`core/nb_expression`): 14 expressões
  cobrindo as 21 emoções do xiaozhi.
- [x] Ferramenta MCP **`self.face.set_expression`** para a IA controlar a
  face por 1–60 s (`7cc0970`).
- [x] **Banner de sistema** (`83f8624`, `203bb78`): faixa discreta embaixo
  para código de ativação, configuração do Wi-Fi, erros e avisos. Corrigido
  um travamento por fonte liberada na troca de tema; 3 boots seguidos sem
  pânico. Visto na tela com os avisos de conexão do boot; ativação, Wi-Fi e
  erros aparecem quando acontecem.

### Toque e LEDs

- [x] **Toque corporal** (`core/nb_touch`, GPIO2/TOUCH2, `2f445dc`): baseline
  calibrado no boot e com deriva lenta, histerese e debounce; tap → feliz
  1,5 s, segurar 1,5 s → carinho enquanto segura + 2 s. Validado com a mão.
  Depois de ~6 h ligado o sensor ficou preso em "tocado" sem ninguém
  encostar (carinho a cada 4 s, corações sem sair): o baseline não segue a
  deriva enquanto há contato. Contato de mais de 60 s agora vira o novo
  baseline (`NB_TOUCH_STUCK`: sai da face de carinho sem virar episódio).
  Falta ver em uso se o travamento não volta.
- [x] **LEDs de humor** (`core/nb_mood`, 2× WS2812 no GPIO21, `b46d69c`): cor
  e efeito por expressão (respirar, pulsar, arco-íris no tonto), transição
  suave, teto de brilho. Teto reduzido 60 → 16 → 6/255 (`61d745a` e o
  `f8b65f9`); 6 aprovado em bancada.

### Qualidade

- [x] **CI** (`aecd6ef`): host-tests com `-Werror -pedantic`, build do
  firmware no container `espressif/idf:v6.1` e scan de segredos, em todo push.
- [x] 9 núcleos C17 puros com host-test: expression, arbiter, touch, avatar,
  mood, scs, motion_safety, banner, hpf.

Validação de fechamento:

- [x] Toque (tap e segurar).
- [x] Brilho dos LEDs em 6/255.
- [x] Banner no boot.

Em aberto (não bloqueia):

- [ ] Ver o banner numa mensagem de erro ou ativação (texto com acento).
- [x] Medir CPU/FPS da face (`behavior/cpu_report`, uma linha `Cpu:` no log
  a cada 30 s, com os contadores de run-time que o build já tinha). Medido
  com o firmware completo (movimento, lembretes, link, memória, wake word),
  parado em repouso: **a face roda a ~15 fps, não a 30** (o timer pede 33
  ms, mas a tela inteira em 16 bits a 40 MHz já leva ≥31 ms só no SPI), cada
  quadro vira 12 chamadas de desenho (fatias do buffer parcial) de ~0,8 ms,
  e a task do LVGL usa ~37% das duas CPUs (~75% de um núcleo), com ~51% das
  duas ociosas e o resto (áudio 8%, movimento 1%, Wi-Fi 1%) pequeno. Não
  atrapalha nada hoje, mas é o maior consumo do robô e limita a fluidez:
  redesenhar só a região dos olhos (união da caixa anterior e da atual)
  deve dobrar o ritmo e liberar CPU. **Feito:** o mesmo código de desenho
  roda também em modo gravação (`Recorder`), que dá a caixa de tudo que o
  quadro desenha e um hash dos parâmetros; só a união da caixa anterior com
  a atual é invalidada, e nada quando o quadro é idêntico. A cada 10 s a
  face inteira é redesenhada de qualquer jeito, então um erro de caixa só
  poderia aparecer como mancha curta. Medido em repouso: de ~15 para ~21 fps,
  a task do LVGL de ~37% para ~18% das duas CPUs e a ociosidade de ~51% para
  ~72%. Validado pelo usuário na tela: sem manchas nem rastros nas trocas
  de expressão, nos overlays (corações, barras, balão, Zs, mão, tonta), no
  banner, no olhar e na piscada.

---

## Etapa 2 — vida própria e memória local — concluída

**Objetivo:** recuperar no ESP32 a autonomia do Noise sem duplicar a máquina
de conversa do xiaozhi. Spec em [VIDA.md](VIDA.md).

**Prova de sucesso:** em IDLE o robô continua contente ou irritado conforme
o que aconteceu; voltar ao IDLE limpa ações temporárias e preserva o humor;
o roteiro de aceitação de VIDA.md §8 passa (registrar → reiniciar →
recordar → corrigir → reiniciar → conferir → esquecer → reiniciar →
ausência); sem microSD o robô funciona e avisa.

1. [x] **Duração da expressão** acima das animações de uma execução
   (`39568c7`): a expressão vencedora fica na pose final com movimento mais
   calmo enquanto valer; ao voltar ao IDLE, um gesto ainda na primeira
   passada termina antes. `core/nb_face_link` liga árbitro e avatar, com
   host-test conjunto. O comando `self.face.set_expression` passou a ser não
   transitório (`83c6033`): dura o prazo pedido mesmo depois de voltar à
   espera, e toque e falha o encobrem sem parar o relógio. Validado em
   bancada: "cara de bravo por 30 s" durou 30 s com o robô em espera; tap no
   meio encobriu e o bravo voltou; tap completa o gesto e carinho mantém a
   face; LEDs acompanharam a face.
2. [~] **Humor** (`core/nb_affect`, `behavior/mood_modifier`, `0c46685`):
   vetor valência × ativação em RAM, volta ao temperamento (+0,10, +0,05),
   valência negativa 2× mais lenta, habituação por chave (fator próprio,
   0,5 por padrão; teto por janela de 30 s), expressão com histerese entre
   feliz, carinhoso, triste e bravo; fonte `MOOD` (prioridade 3, não
   transitória) no árbitro, abaixo da escuta. Estímulos: emoção da
   conversa, tap, pulsos de carinho a cada 4 s, entrada em escuta e falha,
   numa tabela só. Calibração em bancada (`110c0c7` e seguinte): carinho
   com habituação 0,8 → 0,7 e teto maior, escuta só na entrada e mais
   fraca, recuperação 60 → 120 s e limiares 0,25/0,18 para o humor ficar
   ~30 s. Escuta com prazo de 8 s, renovado pela atividade de voz: depois
   da resposta o xiaozhi fica até ~1 min em escuta e a face ciano escondia
   o humor. Visto: habituação da emoção (1,00 → 0,50 → nova janela) sem
   saturar; feliz (amarelo) e carinhoso (rosa) nas conversas. Falta ver:
   carinhoso ~30 s depois de soltar; feliz ~30 s depois da última resposta
   alegre, com a face saindo do ciano ~8 s após a resposta. Fica para
   observar no uso, sem bloquear a etapa 2.
3. [x] **Face V2** (D-011, [FACE.md](FACE.md)): só os estados que já
   existem.
   - [x] Formas (`50b11c9`): campo `crescent` na pose (corte curvo por
     baixo ou por cima, interpolável); poses refeitas sem sobrancelha para
     atento, pensando, feliz, animado, curioso, confuso, irritado, surpreso,
     triste e sonolento; carinhoso e envergonhado ganharam animação própria.
     Funcionando na tela, segundo o usuário. Contente ganhou expressão
     própria para o humor em repouso (cápsulas baixas, LED pêssego,
     `37f90d3`), confirmada na tela; o carinhoso fica para o toque.
   - [x] Camada de overlay e ligação aos estados (`3e4a60e`): `core/nb_overlay`
     escolhe um adorno por vez (fala vence tudo) e calcula a animação; o
     codec mede o volume do mic e do alto-falante. Escuta → 7 barras
     irregulares seguindo o mic; pensando → pontos e, após 1 s, a mão do
     usuário no queixo; fala → balão que surge, pontos no ritmo da voz e
     some 0,5 s depois; carinho → corações e bochechas; envergonhado →
     bochechas. 11 host-tests do núcleo. A mão vem do recorte do desenho do
     usuário (`tools/design/svg_to_lvgl.py`; os vetores perdiam as linhas).
     Pensando só depois de 0,7 s de espera (`cb400a0`), para a
     wake word não piscar três faces em um segundo. Validado em bancada:
     escuta com barras, balão de fala, pensando na conexão demorada.
   - [x] Overlays acompanham os olhos e ficam ~20% menores:
     `core/nb_overlay_anchor` (C17 puro, 4 host-tests) dá o deslocamento e a
     escala a partir do ponto médio dos olhos; barras, mão, balão, corações,
     bochechas e Zs seguem o olhar e a rotação da cabeça. As 3 bolinhas do
     pensando saíram; ficou só a mão no queixo (após 1 s). Compila no IDF
     6.1 e host-tests passam; **falta validar na tela** (tamanho e posição
     da mão e das barras com o olhar nos cantos).
     Pendente do mic: o pensando depois da pergunta depende do VAD local
     voltar a "silêncio", o que o lote atual de INMP441 quase nunca faz (e
     o servidor já começa a resposta ao detectar o fim da fala).
4. [x] **Estados comportamentais** (`core/nb_behavior`,
   `behavior/behavior_modifier`, `930e4b3`): IDLE, ENGAGED (conversa),
   REACTING (toque, até 2 s depois de soltar), SLEEPING (só a partir do
   IDLE; qualquer interação acorda) e FAULT (pegajoso até recuperar), mais o
   modo quieto, que sobrevive a toda transição. Lê o `DeviceState` sem
   duplicar a conversa; a conversa vence o toque. O `BehaviorModifier` é o
   único que chama `EnterIdle`. 10 host-tests, incluindo o invariante: em
   cada caminho de volta ao IDLE o transitório sai e o humor fica.
   Validado em bancada pelo log: carinho e tap (reacting → idle 2,1 s após
   soltar), conversa inteira em engaged → idle. Toque durante a conversa
   só no host-test. Sono e modo quieto ainda não têm quem os acione
   (energia na etapa 3, MCP no item 9).
5. [x] **Personalidade** (`core/nb_personality`): temperamento,
   reatividade, recuperação, lentidão da mágoa e iniciativa num perfil com
   os padrões de hoje; leitor de `chave = valor` tolerante (faixas seguras,
   conta o que aplicou, prendeu, rejeitou e desconheceu), formato em
   VIDA.md §4. O humor recebe o perfil pela board e o boot registra o perfil
   em uso. 9 host-tests. Lido do `personalidade.ini` do microSD desde o
   item 7. Falta usar a iniciativa (etapa 3).
6. [x] **Hora para a memória** (`core/nb_clock`, `memory/clock_service`):
   três níveis (inválida, plausível, sincronizada pelo salto do
   `settimeofday` do xiaozhi), carimbos com `boot_id` + monotônico e hora de
   parede só quando sincronizada, recálculo dos carimbos do boot na
   sincronização ou correção, idade nunca negativa, último instante visto
   no NVS. 10 host-tests com os casos obrigatórios de VIDA.md §5.1 (abaixo
   do piso, plausível após reset, sincronização no meio do boot, futuro
   corrigido no mesmo boot e no seguinte, fuso ±1…±14 h, tempo desligado).
   Visto em bancada: boot 1 → 2, último instante lido de volta, sincroniza
   6–10 s após o boot. Ninguém usa os carimbos ainda: a memória (item 8).
7. [x] **microSD** (`core/nb_store`, `memory/store_service`, `d8fc87c`):
   SDMMC 1-bit nos GPIO 6/15/16, task única dona do cartão, dois slots com
   CRC sobre cabeçalho e conteúdo, log de quadros com `seq` lido até o
   primeiro quadro ruim e cauda rasgada truncada antes de anexar, toda
   escrita sincronizada antes de responder, nunca formata, modo degradado
   com aviso no banner e nova montagem a cada 30 s. 12 host-tests: cada bit
   de cada byte do slot e cada byte do log invertidos, todos os
   truncamentos; o slot mais novo danificado nunca vence. Visto em bancada:
   cartão de 960 MB montado, slot de teste alternando A (geração 1) e B
   (geração 2) entre boots. A personalidade passa a vir do
   `personalidade.ini` do cartão quando existe (visto: 2 chaves aplicadas,
   reatividade 0.60 e recuperação 300 s). Sem cartão: erro logado, nova
   tentativa a cada 30 s; o aviso no boot era coberto pelo "Procurando
   redes Wi-Fi", então ele repete na primeira tentativa e depois a cada
   5 min; na tela ele aparece rápido e os avisos do xiaozhi o cobrem, o que
   ficou aceito assim. Cartão inserido com o robô ligado: montou na
   tentativa dos 30 s e o probe passou; a personalidade do cartão só vale
   no próximo boot. Cortes de energia: ver o teste de bancada no item 8b.
8. [x] **Memória média e longa**: episódios com importância calculada pela
   idade, perfil/fatos/preferências, viés de humor limitado, esquecimento
   que remove derivados (VIDA.md §5, §5.3). Host-test do roteiro de §8.
   - [x] 8a, núcleo (`core/nb_memory`, `core/nb_json`): perfil com chave,
     fatos sem repetição, preferências, episódios com meia-vida por tipo,
     viés de humor puro e limitado, busca sem caixa nem acento, compactação,
     reancoragem na sincronização, esquecimento em três escritas com marca
     pendente, snapshot ilegível trava as escritas. 20 host-tests (14 de
     memória, 6 de JSON) com cartão simulado que perde energia em qualquer
     escrita: roteiro de §8, corte em cada escrita do esquecimento e do boot
     que o conclui, cauda rasgada do log, registros malformados.
   - [x] 8b, casca: `memory/memory_service`, task única dona da memória,
     sobre o `StoreService`; carrega quando o cartão aparece e desliga quando
     ele some. Carinho de 3 s ou mais e conversa de 5 s ou mais (de sair do
     repouso até voltar) viram episódios; a conversa leva o desvio que deixou
     no humor. Viés a cada minuto e logo após a sincronização do relógio;
     reancoragem dos carimbos deste boot; compactação a cada 32 quadros;
     gravação agrupada a cada 5 min. Visto em bancada: conversa de 89 s virou
     episódio (v +0,63, importância 0,52), viés +0,033 no humor; depois de
     reiniciar, o episódio voltou do log e o viés voltou após a sincronização.
     Carinhos de 23 s e 46 s viraram episódios (importância 0,61 e 0,70);
     com eles o viés chegou ao teto de +0,15.
     Teste de cortes (`memory/power_cut_test`, só em build de bancada com
     `-DNB3_POWER_CUT_TEST=1`): memória própria em `cortes_*`, escrita sem
     parar (episódios, fatos, esquecimentos, compactação a cada ~50
     operações), conferida a cada boot. Resultado: 48.600 operações e 975
     compactações sem erro; 7 boots após corte no meio da escrita (4 cortes
     de energia, 3 resets) com 0 falhas: nada rasgado, nenhum esquecimento
     pela metade, último fato confirmado presente e último esquecimento
     confirmado ausente. A memória do robô não foi tocada. A falha do
     dispositivo não vira episódio: hoje ela é erro de rede, não mágoa.
     Mas o `personalidade.ini`, que o firmware nunca escreve, apareceu
     depois com lixo binário de 1 KB: um setor rasgado da FAT ou da pasta
     (todos os arquivos ficavam em `noise/` e cada gravação recriava o
     arquivo) atingiu o vizinho. Correção: cada tipo de arquivo na sua
     pasta (`noise/slot_a/`, `noise/slot_b/`, `noise/log/`, `noise/teste/`;
     o `.ini` sozinho em `noise/`) e slots e log de tamanho fixo (128 KB e
     64 KB), criados uma vez e depois só sobrescritos no lugar; o log
     termina cada quadro com 4 bytes zero e limpar é zerar o começo. Os
     arquivos antigos migram no primeiro boot. O teste de cortes passou a
     conferir também que o `.ini` não muda (arquivo vazio ainda não é
     vigiado). Visto em bancada: migração feita, memória do robô carregada
     (1 fato, 13 episódios), teste no boot 12 sem falhas. O `.ini` também
     passou a ser lido em UTF-8 com BOM e UTF-16 (o "Unicode" do Bloco de
     Notas), e o boot diz o tamanho do arquivo. Teste de cortes repetido com
     o `.ini` no cartão: boots 17 a 23 (cortes de energia de verdade) sem
     falhas, ~32 mil operações, `.ini` igual e lido com 2 ajustes em todos
     os boots, memória do robô intacta. Firmware normal gravado de volta;
     os arquivos `cortes` ficam em `slot_a/`, `slot_b/` e `log/` e podem
     ser apagados.
9. [x] **MCP** (`mcp/memory_tools`): `self.mood.get`, `self.mood.stimulate`,
   `self.memory.recall`/`remember`/`correct`/`forget`, com descrições ricas.
   As ferramentas rodam na task do app e chamam a memória na task dela
   (`MemoryService::Query`); sem cartão respondem "memória indisponível".
   `remember` aceita perfil (com chave), fato, preferência e nota (episódio
   com valência); `forget` aceita um id ou uma categoria (perfil, fato,
   preferência, episódio, tudo). `mood.stimulate` empurra no máximo 0,25
   com teto próprio de 0,25 por janela, abaixo do toque. Ganho do viés da
   memória reduzido para 0,05 depois da bancada (3 ou 4 bons momentos já
   levavam o viés ao teto). Visto em bancada: as 6 ferramentas registradas e
   a memória carregando 5 episódios no boot. Roteiro de §8 pela conversa
   (1ª rodada): `mood.get` e `recall` chamados certo; `remember` nunca foi
   chamado (o LLM disse "está gravado" e nada chegou ao cartão) e `forget`
   veio com um id inventado. O nome e o café respondidos vinham da memória
   do agente no xiaozhi.me, que está ligada e compete com a nossa (item 10).
   As descrições de `remember`, `forget` e `recall` foram reforçadas (única
   memória do corpo, nunca dizer que gravou ou esqueceu sem a ferramenta
   confirmar, `recall` antes de `forget`). 2ª rodada, com a memória do
   agente desligada: o LLM recusou tudo ("memória de longo prazo
   desligada"). 3ª rodada, com a seção "Memória do corpo" no prompt da
   persona: `recall` e `remember` chamados certo, e o nome gravado sobreviveu
   ao reinício (1 registro longo e 9 episódios no boot). `correct` e
   `forget` validados pela conversa pelo usuário (sem log). A observar:
   gostos ditos na conversa às vezes viram nota (episódio, desbota em ~7
   dias) em vez de preferência; se repetir, orientar no prompt.
10. [x] Verificar no console do xiaozhi.me o que a memória do agente oferece
   e registrar em VIDA.md §7: existe, compete com a do robô e fica
   desligada; o prompt da persona leva a seção "Memória do corpo". O que ela
   guarda e por quanto tempo não foi verificado, porque desligada não importa.

---

## Etapa 3 — arcos, energia e iniciativa — implementada

Comportamentos do NB2 recuperados como modifiers sobre o árbitro, sem portar
os núcleos integralmente.

- [x] **Arcos com desfecho** (`core/nb_arc`, `behavior/arc_modifier`,
  VIDA.md §3.4): orientação → execução → desfecho, um por vez, abortados
  por conversa, sono e falha. Birra e perdão (3 taps em 10 s: bravo →
  vira o rosto com piscada lenta → volta e sorri; valência a 0,35 abaixo do
  repouso, 60 s de intervalo), reconciliação (humor 0,15 abaixo do repouso +
  carinho: olha para a pessoa triste → apaixonado, ou contente se a mão
  saiu; valência a 0,35 acima do repouso, 30 s de intervalo) e procura (tédio ≥ 0,9 em repouso, no
  máximo 1 por hora: curioso → 2 a 4 olhadas num padrão que não repete →
  suspiro). Fonte `ARC`, prioridade 45, não transitória; o arco traz o
  próprio olhar e a piscada lenta. 10 host-tests. Gravado e com boot limpo.
  Em bancada a birra saiu e terminou, e taps dentro dos 60 s não a
  repetiram; mas o humor estava alto (v 0,34) e o carinho seguinte não
  reconciliou: os arcos passaram a levar a valência a um ponto em vez de
  somar. Na segunda tentativa a birra levou a valência ao ponto certo, mas
  a face voltou brava depois do sorriso (ativação +0,2 caía perto de
  bravo); a ativação passou a descer 0,1 para a mágoa aparecer triste.
  Na terceira, birra → carinho virou reconciliação, mas abortou quando a
  mão saiu: o carinho só conta 1,5 s depois do toque e começou no meio da
  birra, então sobrava menos de 1 s dos 1,9 s exigidos. Agora só os
  primeiros 0,4 s exigem a mão e o momento triste caiu para 0,8 s. Procura
  vista em bancada: sozinho, aos 18 min de repouso (tédio 0,90), curioso
  3,5 s (3 olhadas) e suspiro 1,8 s; nenhuma outra na meia hora seguinte.
  Reconciliação completa vista duas vezes depois da birra: carinho no fim
  do sorriso → triste olhando a pessoa → apaixonado (valência −0,15 →
  +0,55); na segunda a mão saiu no meio e o desfecho ficou contente. Taps
  seguidos só repetiram a birra depois dos 60 s.
- [~] **Estabilidade em uso longo**: um crash depois de ~3,6 h ligado
  (Guru Meditation na interrupção do SPI do display, `spi_intr` →
  `esp_intr_disable`, só código do IDF na pilha; reiniciou sozinho). Um
  backtrace de um núcleo não diz o que o outro segurava, então o console
  passou a imprimir core dump dos dois núcleos no crash (`b5a5c01`) e
  o boot diz o motivo do último reset. O toque relata nível, pico e erros
  de leitura a cada 30 s (`f0e8ca0`): numa captura sem eventos dá para ver
  se a mão não chegou ou se a tarefa parou. Falta: pegar o próximo crash
  com o core dump.
- [~] **Energia, tédio e circadiano** (`core/nb_energy`,
  `behavior/energy_modifier`, VIDA.md §3.3): energia segue a hora do dia
  (1 de dia, 0,15 de madrugada, rampas às 20–23 h e 6–8 h; 0,8 sem hora
  sincronizada) com constante de 15 min, e sobe 0,25 quando alguém chama o
  robô; tédio cresce no repouso (cheio em 20 min) e cai com companhia. Sem
  mexer no humor: o olhar fica no ritmo mais calmo entre humor e energia;
  sonolento (< 0,35) mostra a face sonolenta em repouso (fonte `ENERGY`,
  prioridade 3; humor desceu para 2) e corta o pensar sozinho; o tédio
  encurta o intervalo dos pensamentos (1,7× a 0,7×); energia < 0,25 com
  10 min de silêncio dorme (`SLEEPING`, olhos quase fechados, sem olhar em
  volta), e toque ou wake word acordam. `self.mood.get` diz energia, tédio,
  sonolento e dormindo. 6 host-tests. Visto em bancada à meia-noite: uma
  conversa até 186 s, dois pensamentos sozinhos (395 s e 1140 s), sonolento
  aos 1370 s (energia 0,35) e dormindo aos 1994 s (0,25). Dormindo ganhou o
  overlay "Zzz" (três Z subindo, pedido do usuário), aprovado na tela. Os
  olhos dormindo pareciam estranhos (crescente sonolento achatado a 12% pelo
  piscar travado); viraram olho fechado de verdade (`nb_avatar_core_set_eyes_closed`:
  só a curva de baixo, altura inteira, sem piscar). Aprovado na tela.
  O olho fechado mudava de forma no meio do sono: ele só troca a curva e as
  pálpebras, e o resto (largura, altura, inclinação, sobrancelha, balanço)
  vinha de quem ganhasse o árbitro. A energia retirava SLEEPY ao se
  recuperar dormindo e o humor assumia; deitado, SLEEPY nem entrava. Agora
  `nb_energy_face` mantém SLEEPY durante todo o SLEEPING com prioridade
  própria (`kSleep` 35: acima de humor, emoção e comando; abaixo de toque,
  arco, reflexo e falha), aplicada na própria transição de sono, junto com o
  fechar dos olhos. LEDs seguem o mesmo violeta no sono. Host-test em
  `test_energy`. Falta ver: o sono com forma estável na placa e o acordar
  com toque e wake word.
- [~] **Idle autônomo guiado pelo humor** (`core/nb_gaze`, FACE.md "Olhar
  autônomo"): a coreografia fixa de 8 olhares saiu. Cada olhar sorteia
  direção (8 mais o centro, nunca uma das duas últimas), alcance, ida e
  tempo parado; ~1 em 4 volta ao centro. Ativação muda ritmo, alcance e
  piscar (calmo: 3,5–7 s parado, piscar 1,5× mais lento; alerta: 1,2–3 s,
  0,8×); valência positiva puxa para cima e para os lados, negativa para
  baixo e com menos centro. Vale no repouso e por cima das poses do humor
  (vencedor do árbitro = humor ou nada); qualquer reação traz o olhar de
  volta ao centro com transição de 0,4 s. O avatar recebe o olhar pronto
  (`nb_avatar_core_set_look`) e o ritmo do piscar. Projeção 3D no lugar do
  2.5D de deslocamentos fixos: olhos sobre uma cabeça esférica (raio 520,
  câmera a 1300, giro a 85% do ângulo da cabeça; reforçado depois da
  primeira olhada na tela) em perspectiva; olhando a 27° para o lado o olho
  de perto vai a ~130% da largura e o de longe a ~36%; para cima ou para
  baixo os olhos andam ~180, achatam ~20% e se inclinam ~7° um para o
  outro. 3D aprovado na tela pelo usuário. As microssacadas continuam. 6 host-tests novos do olhar, 2 do avatar e 1 do árbitro
  (vencedor). Falta ver em bancada: o olhar em repouso não parecer ciclo,
  calmo vs alerta, contente olhando para cima, e a volta ao centro numa
  reação.
- [~] "Pensar sozinho" no repouso, dosado pela iniciativa da personalidade
  (`core/nb_initiative`, `behavior/initiative_modifier`, FACE.md): depois de
  um silêncio em repouso (3,5 min no padrão 0,5; 1 min em 1; nunca em 0) o
  pensando aparece por 4–6 s e some; os seguintes a cada ~7 min (metade a
  uma vez e meia). Sair do repouso interrompe na hora e zera o silêncio.
  Fonte `INITIATIVE` no árbitro (prioridade 4, logo acima do humor). 5
  host-tests (silêncio, dose, interrupção, conversa que nunca deixa, relógio
  dando a volta). Visto em bancada: repouso aos 12 s, pensamento aos 222 s
  (210 s de silêncio) por 4,6 s e volta ao neutro; um carinho depois zerou a
  contagem. Falta ver: se o pensando sozinho, com a frequência padrão,
  parece natural no uso.
- [~] **Padrões consolidados da memória** (`core/nb_memory`, VIDA.md §5):
  episódio que sai na compactação ou com os episódios cheios vira contagem
  por tipo e hora do dia, com soma da valência e início da observação; só
  episódios anônimos contam (nota e episódio sobre registro só saem), então
  esquecer um registro não mexe em contagem; esquecer episódios ou tudo
  leva as contagens. `self.memory.habits` mostra, por tipo, vezes, períodos
  do dia (madrugada, manhã, tarde, noite), o período mais comum e o
  sentimento médio, somando contagens e episódios vivos. 4 host-tests
  (consolidar não muda os hábitos e sobrevive a reboot; empurrados para
  fora contam, sem data como "sem data"; esquecer leva as contagens mesmo
  sem episódio vivo; tipo malformado descartado sozinho). Gravado com boot
  limpo. Em bancada, "quando eu mais te faço carinho?" chamou
  `self.memory.habits` e a resposta veio dos dados (carinho mais de manhã,
  conversa mais à noite, sentimento médio 0,7 e 0,54, "nesses dois dias");
  a pergunta seguinte sobre conversa usou o mesmo resultado. Falta ver: a
  primeira compactação real consolidando.
- [~] **Personalidade ajustando pela rotina** (`core/nb_drift`,
  `behavior/personality_drift`, VIDA.md §4): calor por dia (mágoa 2×,
  conversa 0,5×) move a valência do temperamento até ±0,10 e companhia por
  dia move a iniciativa até ±0,15 (neutra perto de 3 por dia); inteiro só
  aos 14 dias de observação; iniciativa 0 do arquivo fica 0; chave
  `adaptation` (0..1) no `.ini` escala ou desliga. Função pura dos hábitos,
  nada gravado; o arquivo segue sendo a base. 5 host-tests do deslocamento e
  1 do `.ini`. Em bancada, no boot: 1 dia observado, confiança 0,07,
  temperamento 0,10 → 0,11 e iniciativa 0,50 → 0,51. Falta ver: o
  deslocamento crescer ao longo dos dias sem a face parecer outra.

---

## Etapa 4 — movimento com safety — núcleos prontos

**Objetivo:** cabeça com pan e tilt (2× Feetech SCS0009 via FE-TTLinker,
UART 17/18), sempre sob o veto do `motion_safety`, comandada pela IA por
ferramentas MCP.

**Prova de sucesso:** olha e acena; o safety corta com carga real.

Entregue:

- [x] **Protocolo SCS** (`core/nb_scs`, `825cd84`): pacotes ping/read/write/
  sync write, leitura de posição, velocidade, carga, tensão e temperatura em
  uma requisição, big-endian confirmado no código da Feetech, tratamento do
  eco do barramento half-duplex. 27 testes.
- [x] **`motion_safety`** (`core/nb_motion_safety`, `d9a1e22`, `2c35bab`):
  FAULT pegajoso com reset recusado enquanto o problema persiste;
  superaquecimento, brownout, sobretensão, travamento por carga sustentada e
  por não chegar no alvo, heartbeat da task e **feedback perdido** (servo que
  parou de responder), checados também dentro do veto; limites de pan/tilt
  recusam (não ajustam em silêncio). 42 testes.

A fazer:

0. [x] **Tracking sem progresso**: alvos alternados a cada 500 ms com a
   posição parada renovavam a janela de tracking sem fim. Agora, longe do
   alvo, a posição precisa andar mais que a tolerância (20) a cada
   `progress_timeout_ms` (3 s), e alvo novo não reinicia essa janela.
   Regressão no host-test (alvos alternando com servo parado caem em
   `stall_tracking` aos 3 s, sem reset) e o caso contrário (servo lento,
   25 contagens/s, com alvos pulando, segue OK por 6 s); configuração com
   janela 0 é recusada. 44 testes.
1. [x] **Casca da UART** (`motion/scs_bus`): UART1 a 1 Mbaud nas GPIO 17/18,
   flush antes de cada envio, retiro do eco (inclusive eco ainda chegando,
   sem confundir com resposta curta), timeout de 10 ms e 3 tentativas. Em
   bancada os dois servos respondem nos ids do NB2 (pan 1, tilt 2), 0 falhas
   a 20 Hz. Com tick de 100 Hz, esperas de poucos ms viram 0 tick: a espera
   do envio usa 2 ticks e a leitura não bloqueia.
2. [~] **Task de motion** (`motion/motion_service`): única dona do
   barramento; acha os servos (varre o barramento se um id não responde), lê
   posição, carga, tensão e temperatura dos dois a 20 Hz, alimenta o safety
   e faz heartbeat. No boot solta o torque (o safety veta torque também:
   soltar sempre pode, segurar só armado) e confirma relendo o registro.
   Qualquer task pede um goal; o primeiro arma o safety com leituras
   frescas, pré-carrega o goal de cada servo onde ele já está (nada pula) e
   só então liga o torque; todo goal passa pelo veto; FAULT solta os dois
   até o reboot. O firmware normal não pede goal: a cabeça fica solta. Build
   de bancada `NB3_MOTION_BENCH` faz uma olhada pequena em volta. Em
   bancada, com os servos sem a cabeça: armou segurando onde estava (pan
   513, tilt 512), pan foi a 460 e 564 e tilt a 479 e 543 e voltaram, ~16
   rodadas sem FAULT nem leitura perdida. Em FAULT a face fica tonta por
   3 s (fonte `REFLEX`, prioridade `kFault`). Com os dois servos confirmados
   soltos o safety esquece os goals (`nb_motion_safety_released`), então um
   `stall_tracking` pode ser liberado enquanto calor, tensão e carga ainda
   bloqueiam; `self.head.status` explica a parada em palavras e
   `self.head.recover` pede a liberação, que o safety recusa se a causa
   persiste. Servo solto girado à mão para fora da faixa não arma (sem
   FAULT) até ser posto de volta, e o status diz qual. Em bancada: pan
   segurado → `stall_tracking` → face tonta; "por que sua cabeça parou?" →
   a IA leu o status e explicou; "já soltei" → recover aceito; o pan tinha
   ficado em 342, a próxima armação esperou até ele voltar e armou sozinha
   em 518.
3. [~] **Calibração em bancada** (espera a cabeça montada). Limites a
   partir das juntas do CAD (15/11): pan ±90°, tilt 70° para cima e 15°
   para baixo; o firmware fica 5° antes de cada batente (pan ±85° =
   240–784, tilt 65° para cima e 10° para baixo = 480–720), em graus no
   `config.h` e convertidos a 0,3125°/contagem, o fator mais conservador.
   Na placa, sem a cabeça: armou e segurou em pan 512, tilt 515. Falta,
   com a cabeça montada: sentido do tilt (se estiver invertido, "para
   cima" vai contra o batente de baixo e o safety corta), graus por
   contagem (0,3125 do StackChan ou 0,293 da especificação), centro real e
   os limiares novos (tensão 4,5–6,5 V, rastreamento 20 contagens/1,5 s,
   feedback 300 ms).
4. [x] **Ferramentas MCP de movimento** (`core/nb_head_gesture`,
   `mcp/head_tools`): `self.head.look` (yaw/pitch do ponto de vista do
   robô), `self.head.gesture` (nod, shake, center, 1 a 4 vezes),
   `self.head.relax`, além de `status` e `recover`. O núcleo transforma o
   pedido em pontos dentro dos limites do safety (gesto menor perto da
   borda, nod e shake terminam onde começaram; 5 host-tests); a task de
   motion toca os pontos pelo veto e volta a segurar depois de um relax,
   sempre pré-carregando o goal onde o servo está. A ferramenta responde
   ao LLM quando recusa (parada de segurança, servo fora da faixa) e quando
   o pedido bateu no limite. Centro e sentido de cada servo em `config.h`.
   Em bancada, por voz: olhar à esquerda, para cima, sim (×4 e ×2), não,
   frente, soltar e olhar de novo, todos executados sem FAULT; com o servo
   de frente para a pessoa, "esquerda" girou para a direita dela, isto é,
   a esquerda do robô (sentido do pan certo). Falta: conferir o sentido do
   tilt com a cabeça montada.
5. [x] **Comportamentos** (`core/nb_head_follow`,
   `behavior/head_behavior`): a cabeça acompanha o olhar da face quando os
   olhos olham sozinhos (40% do yaw, 30% do pitch; só mudança de 4° ou mais,
   no máximo a cada 1,5 s, movimento de pelo menos 0,7 s), volta para a
   frente na conversa ou numa reação, acena uma vez num tap (no máximo a
   cada 2 s), inclina 5° para baixo no carinho e abaixa 8° dormindo. A IA
   vem primeiro: depois de um pedido dela a cabeça fica 6 s sem se mexer
   sozinha, e depois de "solta a cabeça" fica solta até a IA mexer de novo.
   `self.head.relax` agora volta ao centro antes de soltar. 7 host-tests.
   Em bancada: no boot segurou onde o pan tinha ficado (608), foi ao centro
   e seguiu os olhos em ±8° de pan sem FAULT; direção, ritmo, aceno no tap,
   carinho, frente na conversa e soltar conferidos pelo usuário ("tudo ok").
   Com o firmware normal a cabeça agora fica segurando enquanto acordado:
   acompanhar o aquecimento no uso longo.
6. [~] **Prova com carga real**: segurar a cabeça com a mão e ver o safety
   cortar e travar; reset só depois de soltar. Com os servos sem a cabeça:
   o braço do pan segurado no caminho para 460 parou em 486 (carga 420) e
   o safety cortou por `stall_tracking` 1,6 s depois do pedido, soltando os
   dois; o braço ficou livre na mão e a bancada parou. Um empurrão menor no
   tilt (14 contagens fora, carga 240 por 10 s, temperatura de 25 para
   28 °C) ficou abaixo dos dois limites: rever tolerância ou limite de
   carga média na calibração. Reset validado (recover pela IA, item 2).
   Falta: repetir com a cabeça montada.

Pré-requisito do usuário: servos ligados na placa (alimentação separada do
trilho lógico) e ids conhecidos.

---

## Etapa 5 — vida offline — em andamento

**Objetivo:** o que é local funciona sem nuvem.

- [x] Relógio e agenda locais: a hora vem do SNTP do xiaozhi com o último
  instante visto na NVS (`core/nb_clock`, etapa 2 item 6) e a agenda são os
  lembretes abaixo, também na NVS.
- [x] **Timers e lembretes** (`core/nb_reminder`,
  `behavior/reminder_service`, `mcp/reminder_tools`): até 16, devidos no
  tempo monotônico do boot e, com a hora sincronizada, também numa hora de
  parede, guardada na NVS e que sobrevive a reinício (timer criado sem hora
  e não datado até o próximo boot é descartado e contado); o que venceu com
  o robô desligado toca no primeiro instante com hora, dizendo o atraso. Ao
  tocar, sem nuvem: bipe, face de surpresa, texto no banner e aceno; online
  e sem conversa, o texto vai para a IA como fala do usuário ("Lembrete
  agora: ...") para ela anunciar. `self.reminder.set` (em minutos/segundos
  ou "HH:MM"/"AAAA-MM-DD HH:MM" na hora local), `list` e `cancel`. 7
  host-tests. Em bancada o usuário pediu um lembrete por voz e ele tocou
  ("funcionou"; fora da captura). Falta ver: um lembrete sobrevivendo a um
  reinício e tocando atrasado.
- [x] Comportamentos autônomos no IDLE (sonolência à noite, reação a toque
  sem nuvem): já vêm das etapas 2 a 4 e não dependem da nuvem.
- [x] **Modo offline explícito** (`core/nb_link`, `behavior/link_monitor`):
  online, sem Wi-Fi (endereço sumido por mais de 5 s) ou sem servidor
  (erro de conexão do xiaozhi com Wi-Fi de pé, até uma conversa engatar ou
  o Wi-Fi voltar). O banner avisa na hora, de novo 20 s depois e a cada
  5 min, e diz "Conectado de novo" na volta; lembrete tocado offline não
  tenta passar o texto à IA. 5 host-tests. No boot: "starting -> online"
  logo depois do IP. Validado pelo usuário com o roteador desligado e
  religado: os dois avisos apareceram na tela ("sem Wi-Fi" e "Conectado de
  novo"). Na primeira tentativa apareceu também "sem microSD": o cartão já
  estava sem responder (timeout no comando de inicialização, a cada nova
  tentativa de 30 s) e só voltou ao ser reencaixado; na repetição não houve
  aviso de cartão. Não deu para ligar a falha à queda do Wi-Fi (a captura de
  log não pegou o evento): se o cartão sumir de novo junto com o Wi-Fi,
  conferir a alimentação do módulo (capacitor perto dele, fios curtos).
- [~] **Sons locais no microSD** (`behavior/sound_bank`): lembrete, sem
  internet, conectado de novo e parada de segurança têm som embutido; um
  OGG Opus de até 64 KB em `noise/sons/` (`lembrete.ogg`,
  `sem_internet.ogg`, `conectado.ogg`, `parada.ogg`) o substitui. Lidos ao
  montar o cartão numa task própria e mantidos em memória (o aviso nunca
  espera o cartão); faltando ou não sendo OGG ("OggS" no começo), toca o
  embutido. A pasta `sons/` é criada na montagem. O som de sem internet toca
  só no primeiro aviso. Gravado com boot limpo. Falta ver: um arquivo do
  usuário tocando num lembrete. Para gerar um:
  `ffmpeg -i entrada.mp3 -c:a libopus -ar 16000 -ac 1 -frame_duration 60 saida.ogg`.

---

## Etapa 6 — corpo e acústica — não iniciada

- [~] Placas do corpo (KiCad em `hardware/`). Em 19/11 a placa-mãe única
  com o DevKit foi trocada por duas placas (D-031): cérebro na cabeça e
  energia na base. Boost e servos revistos contra a StackChan (D-032): ILIM
  270k, chave DMP3013SFV, INA226 nos servos, corte do VM por hardware
  (trava de falha 74LVC1G74, watchdog TPS3828 no EN, PTC). Em 19/11 a
  divisão de periféricos passou para o modelo da StackChan, sem IR e NFC
  (D-034): cabeça v0.2 (`hardware/KiCad/placa-cabeca`) com portas A/B/C de 5 V,
  dois microfones, BMI270 + BMM150, LTR-553, RTC PCF8563 e XCLK da câmera
  por oscilador, pinos na D-033; base v0.3 (`hardware/KiCad/placa-mae`) com
  CH32V003 no lugar do MCP23017, toque de 3 áreas por AT42QT1070, sem IMU;
  pescoço de 15 vias sem LEDs nem botão (conferido pino a pino entre J15 e
  J1); placa de portas só com o USB-C de carga. ERC das três placas sem
  erros, sem redes de um pino só. Falta:
  - tela em fita a definir (conector definitivo e backlight);
  - definir a janela do LTR-553 na frente (footprint desenhado em 20/11
    pelo datasheet: emissor no lado dos pinos 4/5);
  - conferir no datasheet: Rs do AT42QT1070, lado dos contatos do FH12 com
    a fita da câmera, oscilador de 20 MHz com o OV2640;
  - conferir o stall dos SCS0009 contra o ILIM e o PTC (medir na bancada);
  - bateria (3,7 V, 3000 mAh, 73 x 55 x 5 mm, já em mãos): a proteção só
    pode cortar acima de ~6 A de pico (boost até ~4,4 A + SYS ~1,5 A);
    descobrir pela etiqueta e pelos CIs da placa de proteção;
  - firmware do CH32V003 (registradores I2C, LEDs, botões, EN do ESP,
    watchdog só a pedido do ESP; gravado uma vez pelo SWIO com um
    WCH-LinkE, depois com bootloader I2C atualizado pelo próprio ESP, como
    os coprocessadores de produtos comerciais) e do `motion_safety` para o hardware novo
    (alerta do INA226, alimentar o watchdog a cada ~300 ms, liberar a
    trava só no reset explícito);
  - layout v0 das três placas em 20/11 (`gen_pcb.py` posiciona: conectores
    nas bordas e CIs fixos, passivos encaixados perto do CI;
    `fanout_pcb.py` puxa via de cada pad de GND e do BMM150 antes do
    Freerouting; `route_pcb.py` roteia). Base 73 x 65 mm e cabeça
    68 x 54 mm, 4 camadas; antena do módulo para fora da borda de cima da
    cabeça. Placa de portas 100% roteada. Base e cabeça sem violação de
    fabricação, mas com 3 e 4 ligações em aberto (base: BOOST_BOOT,
    BOOST_EN, SPK_N; cabeça: CAM_HREF, CAM_Y7, TP_RST e SCL do BMM150),
    a fechar à mão ou com outro ajuste de posicionamento. Falta ainda:
    tamanho e furos da cabeça contra a carcaça e a tela, alargar o caminho
    de corrente dos servos (VM a 0,4 mm hoje) com polígonos e revisar o
    posicionamento antes de gerar Gerber. STEP das três placas em
    `hardware/KiCad/3d` para a modelagem; peças sem modelo na biblioteca do KiCad
    (conector do pescoço, USB-C, microSD, servos, indutores, PTC, QFNs,
    LTR-553) entram como caixa do contorno do corpo com a altura do
    datasheet (`box_models.py`).
  - cabeça no Altium em 50 x 50 mm (D-038, `hardware/Altium/nexo-cabeca-layout-novo`,
    27/11): esquemático com liga/desliga MAX16150 e reset 3 s (LMV331 + RC),
    TVS no +3V3, footprints novos na PcbLib; ECO aplicado; contorno, 2 furos,
    keep-out da antena e as 114 peças pela planta 7c (12 na face de baixo),
    polígonos refeitos. DRC de cobre só com uma lasca de máscara GND-GND.
    Em 28/11: room antiga `nexo-interface-lcd-touch` apagada (e "Generate
    Rooms" desligado), designadores do mesmo tamanho e ao lado da peça (83
    visíveis, 31 escondidos onde não cabem; nenhum sob corpo 3D), DRC de
    silk contra silk zerado; botões com corpo 3D extrudado (sem STEP real).
    Erros corrigidos: silk contra máscara, lasca de máscara e ERC do
    MIC_DOUT (pino SD do ICS-43434 em Hi-Z no símbolo); ERC sem erros.
    AW9523B em 0x5A (D-039): P0 nasce Hi-Z, CAM_XCLK_EN/CAM_PWDN/PORT_PWR_EN
    remanejados para pinos cujo estado de reset bate com os resistores.
    Datasheets conferidos: MAX16150 (pinagem e CLR ativo baixo; R34 do CLR
    passou para PWR_EN) e TS-1010-C-A (2 terminais, footprint confere;
    furos dos pinos-guia de 0,41 para 0,75 mm). Falta: apagar o símbolo
    +3V3 solto ao lado do R34 no esquemático, rotear.
    Roteamento automático pelo MCP do Altium em 28/11 (D-040), 4 camadas:
    ~98 % das ligações; +3V3 em polígono na Mid2, GND na Mid1 e no Bottom.
    BMM150 (WLCSP de 0,4 mm) ligado com via de 0,15/0,25 mm no pad de B2
    (+3V3, A1 unido a B2 por trilha) e de B4 (SDA); TP7 com pad de 1 mm e
    deslocado para abrir espaço. USB_DP/USB_DN roteados (até 10 vias).
    DRC: sem curto nem furo a furo; 8 ligações em aberto (+3V3 de U4.24,
    R9 e J4.8, GND de U7.6, PWR_OFF_N, CAM_RESET, SPI_MISO em U3.21),
    3 folgas do SDA/ALS_INT contra o keep-out da antena, 47 lascas de
    máscara abaixo de 5,1 mil, 6 silk contra máscara, 4 antenas de trilha.
    Vias em pad pedem preenchimento e tampa na fabricação.
    Em 30/11: os 29 pads de J1, J8, J9 e J10 estavam sem rede no PCB (o
    esquemático já estava certo); redes atribuídas pelo esquemático e
    PcbDoc salvo. As trilhas que já chegavam batiam com as redes. A
    atribuição em lote (pcb_bind_pad_nets) deixou os pads presos a outro
    objeto de rede de mesmo nome e o DRC acusou 57 curtos; reatribuídos
    por obj_modify, polígonos refeitos e os dois MP do J1 costurados ao
    GND. DRC sem curto; em aberto SPI_SCLK (J4.4), SDA (U7.14) e dois
    trechos de +3V3 (perto do J9 e do U4), 3 folgas contra o keep-out da
    antena, C17 a 3,88 mil de uma via e 1 furo a furo perto do J1.13. Proposta de novo arranjo (AW9523
    ao centro, botões trocados de lado, câmera na coluna direita do
    módulo com Y9 no IO48 e SD_CS mantido no IO43, Mid2 sem sinal) testada
    com roteador próprio: 168 vias de sinal contra 282, ainda sem as
    ligações do J1; não aplicada.
    Em 30/11, na cópia `nexo-cabeca-layout-novo-v2.PcbDoc` (D-041): arranjo novo
    e troca de 14 pinos aplicados, roteamento de teste corrigido. Furo a furo
    39 → 0, folgas 11 → 0, ilhas de GND ligadas, vias cobertas por máscara
    (lascas 221 → 2). CAM_RESET ligado do J3.19 ao R8 por baixo do módulo e
    tirado do AW9523 (U4.14 livre). DRC: nenhuma ligação em aberto, folga,
    curto ou furo; restam 2 lascas de máscara entre pads (C16/R9, C16/C9) e
    88 de serigrafia. Placa e esquema salvos. Troca de pinos aplicada nos
    rótulos do ESP no esquema (salvo); as 81 redes batem pino a pino com a v2 (as
    duas folhas abertas). ERC com o projeto aberto: nenhum erro, 10 avisos
    (um +3V3 solto ao lado do R34, GND com pinos marcados como I/O e 8 redes
    sem pino de saída, todas de passivos ou entradas), nada nas redes
    trocadas. Limpeza: apagados o +3V3 solto e 4 marcas de sem-ERC em pinos
    do U4 que já estão ligados; na placa nenhuma trilha com ponta aberta, via
    sem uso ou cobre sem rede. ERC: 9 avisos; DRC sem mudança. Esquema
    salvo. Serigrafia e máscara na v2: C16 2 mil para a direita (lascas
    2 → 0), apagada uma abertura de máscara solta de 9×24 mil junto às
    vias de terra do U3 (vinha da placa original), 35 designadores e os 3
    rótulos de porta reposicionados, e 11 designadores ocultos por falta de
    lugar (C13, D5, R6, R13, R19, R34, R40, U17; J8, J9 e J10, que os rótulos
    das portas já identificam). DRC 90 → 15, todos de linhas dos próprios
    footprints: 10 entre 6,4 e 9 mil de pad (J1, U12, U14, U2; acima do
    mínimo de fábrica de 0,15 mm) e 5 sobre pads no canto U17/R34/J8/X1. Nesse
    canto o R34 entra 0,15 mm no contorno do J8 e o U17 encosta; o J8 não tem
    modelo 3D, então falta conferir no desenho do conector se o corpo chega
    ali. Placa salva. Canto do J8 conferido com o corpo real do conector
    (F.Fab do footprint JST PH S4B-PH-K do KiCad): o corpo não toca em
    nada, mas o pad 2 do R34 ficava 0,05 mm sob a orelha do pino 4; R34
    movido 10 mil para a esquerda (folga de 8 mil), trilhas PWR_EN e
    PWR_OFF_N ajustadas, serigrafia do J8 e do U17 aparada sobre os pads e
    a marca de pino 1 do U17 trocada por um ponto acima do canto. DRC 15 →
    10, só os de 6,4 a 9 mil (J1, U12, U14, U2). Regra serigrafia-máscara
    passada de 10 mil (só pads) para 6 mil = 0,152 mm (todos os objetos),
    o mínimo de fábrica de 0,15 mm arredondado para cima; o caso mais
    apertado da placa tem 6,4 mil: DRC 0. Placa salva. Pinos do U3
    (ESP32-S3-WROOM-1-N16R8) conferidos no datasheet v1.8: flash quad e
    PSRAM octal em VDD_SPI de 3,3 V (1,8 V só no N16R16VA), então IO47
    (AMP_DIN) e IO48 (CAM_Y9) trabalham em 3,3 V; IO35/36/37 (pinos 28–30)
    livres, como a PSRAM octal exige; o VDD_SPI de módulo com PSRAM vem
    fixado por eFuse e ignora o IO45 (LCD_DC, ligado direto ao J4 sem
    resistor). Atenção ao IO46 (PORTC_TX): se o aparelho ligado na porta C
    puxar a linha para cima, o modo de gravação com BOOT apertado não
    entra. Comparada com a página de capacidades da JLC (4 camadas): trilha
    e folga de 0,1 mm, máscara, serigrafia-pad, furos metalizados (J8–J10,
    rasgo do J2) e planos a 0,3 mm da borda passam. A conferir ou corrigir:
    375 vias de 0,15/0,25 mm são o mínimo da JLC e custam a mais; 120 vias
    ficam a menos de 0,2 mm (furo até trilha) e os planos internos a
    0,15 mm do furo, onde a JLC pede 0,2 mm; furos sem metalização de
    0,4 mm no SW1/SW2 (JLC: mín. 0,5 mm); pad MP do J1 a 0,10 mm e trilha
    BOOT a 0,17 mm da borda (JLC: 0,2 mm); 6 vias encostadas em pads (R19,
    R34, C10, C18, U4.21/24) e 5 abertas no pad térmico do U4; pads de
    0,2 mm do BMM150 (U8) pedem acabamento ENIG; texto de 0,72 mm e linhas
    de 0,12 mm na serigrafia, abaixo de 1,0 mm e 0,15 mm. Corrigido:
    furos do SW1/SW2 em 0,5 mm; pads MP do J1 encurtados 5 mil do lado da
    borda (0,23 mm) e trilha BOOT 2 mil para dentro (0,22 mm); regra
    `Clearance_Planos_Internos` de 0,15 mm para os planos GND e +3V3
    internos (furo a 0,2 mm do cobre); vias do R19, R34, C10, C18 e
    U4.24 movidas de 0,5 a 12 mil, com o furo fora da abertura do pad e
    10 mil entre furos. DRC 0, placa salva. Ficam: a via do U4.21 (sem lugar livre em
    30 mil, o furo entra 0,07 mm no pad), as 5 do pad térmico do U4, as
    vias de 0,15 mm a menos de 0,2 mm de trilhas nas faces externas,
    ENIG e a serigrafia. Falta também criar o mapa de pinos da cabeça no
    firmware.
  - harness de engenharia de hardware em 01/12 (D-042):
    `.agents/skills/senior-pcb-hardware-engineer` com 32 referências,
    11 perfis, 16 workflows, checklists DR0–DR6, 31 templates, 13 agentes e
    scripts testados (43 testes); `AGENTS.md` na raiz e estado em
    `hardware/engineering/STATE.md`. Rodado só em leitura nas placas do
    KiCad (cabeça n16r8: 94 peças; placa-mãe: 114 peças, 1074 trilhas,
    361 vias). Nenhuma placa alterada. Falta: validar uma escrita no Altium
    pelo harness (Altium estava fechado), primeira auditoria DR5 da cabeça
    v2 e confirmar as revisões das normas IPC.
  - skill v2.0 em 01/12 (D-043): integra o eda-agent em vez de duplicá-lo.
    Entram 4 scripts (`altium_to_neutral`, `check_layout_rules`,
    `compare_layouts`, `connectivity_snapshot`), o workflow
    `layout-iteration-loop` e 2 referências (integração e regras de layout).
    Os testes passaram de 43 para 51 e incluem fixtures com respostas reais do
    MCP. Escritas validadas ao vivo numa placa descartável: mover peça,
    trilhas, vias, largura por rede, desroteamento, apagar, checkpoint, tidy e
    plano em dry-run. Correções medidas: laço do C3 de 9,9 para 4,2 nH e
    conectividade com hash idêntico. Também foi medida uma regressão: alargar
    a rede inteira elevou o DRC de 19 para 26, e o estreitamento na entrada do
    pad baixou para 20. Nenhuma placa real alterada. Falta: testar a
    restauração de checkpoint e usar o laço na auditoria DR5 da cabeça v2.
  - auditoria DR5 da cabeça v2 em 01/12 (`AUDIT_ONLY`, perfil `jlcpcb`):
    relatório em `hardware/engineering/boards/cabeca/audits/2026-12-01-DR5.md`,
    evidências em `.../evidence/2026-12-01-dr5/`. Resultado **Bloqueado**:
    R13 colidia com a base do microSD J5 (P1, confirmado no 3D); corrigido
    no mesmo dia com o R13 na face inferior (DRC 0, conectividade igual). P2: sem nome e
    revisão na serigrafia, texto de 0,72 mm, 375 vias 0,15/0,25 no limite da
    JLC, vias abertas no EP do U4, sem fiduciais, 18 peças sem courtyard,
    regras de DRC nunca aprovadas. Placa intacta (hashes iguais). Falta:
    decisões de fabricação, correções com autorização e export para a DR6.
  - skill v2.1 em 01/12 (D-044): segurança das escritas (portão `guard_board`,
    restore de checkpoint exercitado numa placa descartável e provado por
    `compare_board_state`), captura única e conferida (`capture_board`),
    `connectivity_report` com seis verdictos e PW-001…005 pela corrente real.
    70 testes (eram 51). Na cabeça v2, só leitura (hash do `.PcbDoc` igual):
    5 de 5 contagens batem, e físico, esquemático×PCB, não roteados, curtos,
    polígonos e lógico passam. Falta: orçamento de corrente real da cabeça
    (o PW rodou com correntes de exemplo), confirmar a parede da via com a
    JLC e QA independente (`hardware-qa-reviewer`) da v2.1.
- [ ] Placa carrier e case com acústica tratada (mic longe do alto-falante e
  do ventilador, vedação do furo do mic).
- [ ] Decidir AEC: desligado por enquanto (D-024), porque a fala do usuário
  chegava em pedaços ao servidor e interromper passa a exigir o botão BOOT. A
  referência por software (D-021) continua disponível; codec com loopback
  (ES7210/ES8311) ou CoreS3 só se o corpo trouxer eco que ela não segure.
- [ ] Dois mics só com geometria fixa definida pelo corpo. Na placa da
  cabeça já estão os dois conectores (D-034): o segundo mic divide DIN 39,
  BCLK 40 e WS 41 com o primeiro, no outro slot (L/R em 3,3 V); sem pino novo. Muda a captura
  para estéreo e o pipeline de wake word do esp-sr. Antes, medir um mic de
  outra origem (etapa 0).
- [~] Tela da cabeça (pan-tilt): **JD9853 2,01" 240x296** instalada e
  validada na placa em 13/11 (D-028): face certa, cores certas, sem faixa de
  lixo, texto legível. Init de fábrica do JD9853 por cima do painel ST7789 do
  IDF, sem o `esp_lcd_panel_init`; RES no 13, BLK no 9 em PWM (backlight do
  xiaozhi, brilho salvo). Não tem touch. Falta:
  - **SPI a 80 MHz:** [x] na bancada em 13/11, imagem limpa. Com o robô
    parado o fps não muda (~21-22, o limite é o desenho), e o LVGL cai de
    ~18% para ~14% de CPU. Falta repetir com o cabo definitivo do pan-tilt,
    movendo a cabeça pelos extremos (60 MHz é o meio-termo se falhar).
  - **Borda assimétrica:** em TFT o chip fica no vidro, e por isso um dos
    lados curtos é sempre mais largo. O vidro preto é simétrico; como a face
    tem fundo preto, a carcaça centraliza no vidro e o firmware desloca a
    face pela metade da diferença. Medir a borda desta tela e pôr a
    constante no `config.h`.
  - **Escala da face:** `kDesignScale` segue o da tela de 320; conferir se a
    face respira bem nos 296 e nos cantos arredondados.
  - **Ícones nos cantos arredondados (14/11):** os overlays (bolha de fala,
    Zs, corações, barras) e o ícone técnico (Wi-Fi riscado, segurança) agora
    ficam dentro de uma área segura com cantos curvos
    (`DISPLAY_CORNER_RADIUS` 40 e margem 4 no `config.h`, chute inicial); o
    ícone técnico saía 6 px para fora à direita porque ainda usava a tela de
    320. O banner subiu para margem 10. Conferido na tela em 14/11: nada
    cortado.
  - **Alternativa com touch** (se a JD9853 não servir no corpo): Waveshare
    2inch Capacitive Touch LCD, 240x320, ST7789T3 + CST816D, conector
    GH1.25 com trava. Descartadas: MIPI DSI (o S3 não tem), RGB paralelo
    (~20 fios pelo pan-tilt) e 3,5" (pesada demais para o SCS0009 no tilt).
---

## Pendências transversais

- [~] **Tela de boot (D-037):** Despertar aprovado em 23/11 no lugar da
  Sintonia (13 fps com os grãos). Feito: `nb_boot_seq` (abertura, nome
  respirando até o servidor, limite de 15 s, final de 1,75 s, pulo, orelhas e
  sons na mesma linha do tempo) e `nb_boot_render` (linha que abre no nome,
  reflexo, dobra, linha até os olhos, abertura, piscada) com `test_boot`;
  `nb_led_anim_render_levels` com teste em `test_led_anim`; `BootEars` liga a
  tela ao MoodLights; três sons embutidos (zumbido, acorde, olá). Placa
  (23/11): 21 fps na abertura, 23 esperando, 19 no final; tela de boot de
  14,7 s com 11 s esperando o servidor; nenhum som descartado. Falta: conferir
  a olho e de ouvido (orelhas, sons, emenda com o avatar), trocar o glifo
  Arial Black pela Unbounded.
- [~] **Busca na web (D-036):** `self.web.search` chama o Tavily direto do robô;
  núcleo `nb_web_search` e leitor tolerante `nb_json_text` com host-tests
  (`test_web_search`, `test_json`), chave em `firmware/.env` (modelo em
  `firmware/.env.example`) e padrão `tvly-` no scan de segredos. Falta: build,
  gravação e teste de voz com perguntas atuais; medir no log `web_search` o
  tempo da busca (loop principal parado) e a memória interna mínima; conferir
  as respostas sem rede e com chave inválida; ajustar a descrição se o LLM
  não chamar a busca quando deveria.
  - Placa (23/11): duas buscas por voz, HTTP 200, 5,8 s (primeira, com
    DNS + TLS) e 2,9 s; memória interna livre ~29 KB durante a busca, mínima
    de 22 KB desde o boot, sem erro nem reinício; a tela seguiu a 23 fps com
    o loop principal parado. Clima de Curitiba foi para o `get_weather` do
    servidor (respondeu Brasília): a descrição agora manda usar a busca para
    cidade citada. Tempo limite por espera subiu para 8 s e o log registra a
    frase, `news` e o período pedidos.
  - A mão de pensando não aparecia durante a busca: o aviso `% <ferramenta>...`
    do xiaozhi.me contava como primeira frase da resposta. `nb_turn_is_tool_call`
    (host-test) faz a face ignorá-lo; na placa a mão aparece durante a busca.
  - Segundo teste (23/11): 4 buscas, 2,3–3,6 s, clima de Curitiba certo (o LLM
    ainda tenta o `get_weather` antes e completa com a busca); memória interna
    mínima caiu para 19 KB na terceira busca. Falta: sem rede e chave inválida.
- [x] **Panic no boot na troca de tema dos assets (23/11):** `Cache error`
  (Dbus write rejected) no `taskLVGL`, dentro de `lv_free` do pool TLSF ao
  desenhar o olho (`Painter::Line`), no mesmo instante de "Refreshing display
  theme"; o boot seguinte passou. Não há rastro da busca no backtrace.
  Causa (`f90ef4e`): o `Assets::LvglStrategy::Apply` do xiaozhi cria a fonte
  dos assets (`cbin_font_create` → `lv_malloc`) no main task sem o lock do
  LVGL, e com `LV_OS_NONE` o heap do LVGL não tem mutex próprio: corre com o
  `taskLVGL` alocando máscaras de linha. O descritor da fonte começa com dois
  ponteiros para o mmap dos assets, que caem justamente nos campos de lista
  livre do bloco TLSF; o `block_remove` seguinte escreve no flash mapeado
  (0x3d3165d8), que o cache recusa. Não é acesso à PSRAM com cache desligado:
  esse caso tem outro bit (`DBUS_ACS_MSK_DC`) e outra mensagem. Correção: o
  patch segura o lock (recursivo) do display do fim dos srmodels até o fim do
  `Apply`; `FaceDisplay::SetTheme` também pega o lock (a ferramenta
  `self.screen.set_theme` o chama sem ele). Host-tests 51/51, build limpo e,
  na placa (23/11), 10 boots seguidos por reset, todos passando por
  "Refreshing display theme" sem panic nem timeout do lock, até "Em espera".
- [~] **AEC/gate após revisão de bancada:** delay selecionável por Kconfig,
  mantido o default 120 sem alegar medição; comparação 120 × 0 documentada e
  teste host de reordenação das callbacks. Gate exige três quadros consecutivos
  para renovar o hold e dois junto à transição para liberar pré-áudio no fim do
  playback. Incluídos testes de picos isolados e fala sustentada, e medição
  opt-in do tempo da consulta protegida por mutex. Pendente validar A/B,
  captura mic/ref, fala simultânea, falsos positivos e fala curta na placa.
- [~] **Ensaio AEC 120 × 0 interrompido:** observado offset de −240 a 0
  amostras, saturação e contadores de captura descartada. Com delay zero a
  placa reiniciou com `last reset: panic`; o usuário relatou que a frase
  havia terminado normalmente. O backtrace não foi capturado.
  Imagem 120 restaurada. TV estava ligada, portanto os registros de gate
  não estabelecem qual AEC é melhor. Investigar o panic e repetir de forma
  controlada antes de mudar o default; dados em [AUDIO_VALIDATION.md](AUDIO_VALIDATION.md).

- [~] **Barramento dos servos:** com os servos sem resposta (log de 01/11) o
  `nb_motion` chegou a ~38–44% da CPU e o IDLE0 deixou de rodar (avisos de
  task watchdog). Causa no código: `ScsBus::Transact` lia a UART com timeout 0
  em laço apertado, 3 tentativas × 10 ms por leitura, e o `Release()` em FAULT
  repetia isso a cada ciclo. Corrigido (`ff74627`): a espera dorme em leitura
  bloqueante de 1 byte, e o núcleo `nb_bus_backoff` (host-test) reduz o ritmo a
  uma tentativa a cada 500 ms após 5 ciclos sem resposta, só enquanto a safety
  não está armada; armada, o ritmo cheio continua e a safety dispara
  FEEDBACK_LOST sozinha. `nb_scs_decode_feedback` rejeita posição > 1023 e o
  log de 5 s mostra `bus: timeouts/bad frames/rejected` (`d327f43`).
  - Bancada (placa `90:e5:b1:cc:3d:58`, 115200, 01/11): `nb_motion` de ~28% para
    ~1% com o barramento ruim e para <0,3% com os servos desligados, sem avisos
    de watchdog. A imagem anterior (mesmos servos) já tinha as leituras
    perdidas e as posições absurdas: não foram regressão do ajuste.
  - Com os servos a 4,7–4,9 V houve ~15% de leituras perdidas, posições
    absurdas (até 65031; uma de 767 passou, dentro da faixa) e FAULT
    `feedback_lost` aos ~6 s do boot. Depois, a 5,1–5,2 V, 5 boots seguidos
    ficaram limpos (176 tentativas cada, todas `ok` na primeira, ~0,55 ms por
    leitura, sem eco do adaptador, safety armada e segurando, 0 FAULT). A
    alimentação dos servos é a hipótese mais forte; não foi provada nem se sabe
    o que mudou entre as capturas.
  - Falta validar: movimento durante conversa longa (corrente do servo com o
    áudio), a tensão dos servos sob carga e uma checagem da posição contra o
    curso físico do eixo. Não prova que seja a causa dos reinícios anteriores,
    que seguem sem backtrace.
- [~] **Modo Wi-Fi sozinho ao ligar o cabo CH343:** plugar o cabo reinicia a
  placa e, em parte dos boots, puxa o GPIO0 (BOOT) por 9–10 ms (medido em
  01/11). O filtro padrão do botão é de 10 ms, então o pulso virava clique e,
  durante a inicialização, abria o modo Wi-Fi: 3 de 4 boots registrados e 4 de
  4 no relato do usuário, que também achava o Nexo difícil no boot seguinte.
  Agora o modo Wi-Fi exige segurar o BOOT por 3 s e o clique na inicialização é
  ignorado: em 4 ciclos registrados, 2 pulsos ignorados e nenhuma entrada no
  modo; o usuário confirmou o fim do sintoma e a ativação normal do Nexo. O
  filtro subiu para 30 ms para barrar o pulso também com o robô já ligado,
  onde ele abriria uma conversa.
  - Falta validar: o filtro de 30 ms na placa (compilado, não gravado) e se o
    pulso vem do Windows ao reconhecer a porta (hipótese; testar com carregador,
    sem PC). O reset ao plugar é elétrico e continua. Causa do Nexo difícil não
    provada: os logs daqueles boots não mostram ruído nem notas diferentes.
- [~] **Comparação dos modelos Nexo:** após relato de dificuldade para
  ativar em repouso, preparado por solicitação do usuário o modelo anterior,
  que havia detectado sua voz em quatro tentativas registradas. O modelo
  novo permanece em `wake/nexo.tflite`; `NB3_WAKE_PREVIOUS_MODEL=y` seleciona
  `wake/nexo_anterior.tflite`. Cutoff e demais ajustes de áudio preservados.
  Validado em 31/10: flash conferido por digest, log `model previous` e usuário
  relatou que a ativação melhorou bastante. Ainda faltam contagem controlada,
  outras vozes/distâncias e teste prolongado de falsos disparos; não é possível
  atribuir a causa exclusivamente ao modelo com essa observação.

- [~] **Correções da auditoria de áudio de 30/10/2026**: fila do pré-áudio
  dimensionada para a rajada, cache
  Nexo ligado ao encoder, fallback por Kconfig compilável, manutenção do gate
  com nível/histerese, proteção de filas/DMA/cauda após `tts stop` e etiquetas
  VAD preservadas entre quadros. Diagnósticos opt-in e analisador de WAV
  mic/ref preparados. O AEC mantém 120 amostras, agora corretamente chamado
  **delay**; alinhamento físico e ajuste de NLP/NS continuam pendentes.
  Plano e critérios em [AUDIO_VALIDATION.md](AUDIO_VALIDATION.md).

- [~] **Ajustes de 01/11/2026 (sessão de uso)**: implementados, falta validar
  na placa.
  - Microfone surdo após "Nexo": o patch passa a ler o I2S entre a detecção e o
    voice processing, guarda ~700 ms em anel na PSRAM (`core/nb_pcm_ring`, com
    host-test), reenvia antes do áudio ao vivo e pula o warm-up de 120 ms. O
    AFE não é alimentado nesse intervalo (o anel o bypassa), então não há
    consumo sem voice processing. Aceite: delta de `dropped` = 0 por
    ativação; frase sem pausa completa em 5 de 5.
  - Início perdido ao interromper: o `BargeInFilter` agora loga há quantos ms a
    fala começou e avisa quando passa do que o pré-áudio guardou (540 ms). Só
    subir o teto (~1,2 s na PSRAM) se o log confirmar a hipótese.
  - Reinícios: o panic handler grava razão, PC e backtrace em RTC
    (`diag/panic_record.c` via `--wrap=esp_panic_handler`, formato em
    `core/nb_panic_record`, com host-test) e o boot seguinte loga em formato
    `addr2line`. Não corrigir nada antes de ter um backtrace.
  - LEDs da cabeça: `core/nb_conv_led` dá prioridade ao estado de conversa
    (escutando verde, falando azul, aguardando âmbar provisório), com
    histerese de 1,5 s; em espera volta ao humor. Cores a confirmar na placa.
  - Animações dos LEDs (14/11, 4 LEDs, dois de cada lado da cabeça, cadeia
    da esquerda para a direita em `config.h`): `core/nb_led_anim` (host-test
    `test_led_anim`) desenha cada LED em ponto flutuante e quantiza com
    difusão de erro a 250 Hz (timer de 4 ms), para fades lisos no brilho
    6/255; troca de modo com crossfade de 400 ms e abertura no boot (cada
    lado acende a, depois b). Modos: humor com brilho ondulando entre a e b,
    escutando que cresce com a voz do usuário (nível do mic), pensando com
    luz deslizando a ↔ b, falando que segue a voz do robô com b como eco, e
    giro de matiz quando tonto. O dithering piscava no sono: o violeta de
    SLEEPY no brilho 6/255 pede 0,04 a 0,2 de passo por canal, o que vira
    pulsos de 10 a 50 Hz, cada canal num ritmo. Agora um canal apagado só
    acende a partir de 0,40 de passo e um aceso apaga abaixo de 0,30
    (histerese; host-tests do piso). Falta: validar na placa o ritmo de cada
    modo e o sono sem piscadas.
  - Sem mudança de código ainda: eco do robô no mic (medir com a captura
    mic/ref de `AUDIO_VALIDATION.md` antes de mexer em volume ou ganho) e
    corte de fala nas pausas (A/B `asr_speed` slow x normal no console, 10
    repetições cada).

- [~] **Wake word "Nexo" com microWakeWord** (D-020): `wake/micro_wake_word`
  roda o modelo no TFLite Micro (`esp-tflite-micro` 1.4.1, componente
  `nb_tflite`) com as features do `pymicro-features` v2.0.2, o mesmo código
  do treino; `core/nb_wake_detect` decide (média de 5 probabilidades acima
  de 0,90, ~1 s de aquecimento a cada ativação) e registra os quase-acertos
  acima de 0,40 com o pico, para calibrar o cutoff. Entra no AFE do xiaozhi
  como terceiro detector (patch), com o áudio já processado; "Jarvis" fica de
  reserva por Kconfig. 12 host-tests. Na placa: memória de trabalho de 26 KB
  em PSRAM, AFE com `detector: microWakeWord`. Validado com a voz do usuário
  (2026-10-30): "funcionou perfeitamente" em várias tentativas; nas 4
  capturadas, o ASR ouviu "Nexo" e a média ficou entre 239 e 253 (cutoff
  229), sem quase-acertos. Modelo atual: 1000 amostras de 2 vozes Piper,
  negativos em inglês, ROC com 0 rejeição e 1 falso aceite em ~5 h no cutoff
  0,73. Falta ver: falsos disparos em repouso com TV/conversa em PT-BR
  ("sem nexo", "anexo", "complexo"; um possível disparo sem fala aos 44 s
  da captura, sem a linha da detecção no log), outras vozes e distância de
  3 m; depois retreinar com gravações reais e negativos em PT-BR.
- [~] **Origem de cada conversa no log** (`core/nb_talk_origin`, casca
  `behavior/talk_origin`): após relato de conversas abertas sem "Nexo", cada
  saída do repouso loga `TalkOrigin: Conversation from wake|button|reminder|server`
  e, na volta, a duração e quantas respostas o robô deu. BOOT e lembrete
  marcam antes de pedir a conversa; repouso → conectando sem marca é o wake
  word; pular o conectando é o servidor (`tts start`/`notify`). 12
  host-tests (`test_talk_origin`). Validado na placa em 20/11: "Nexo" →
  `from wake` (média 233, só 4 acima do cutoff 229), fim com 107,5 s e 4
  respostas; clique de 105 ms no BOOT → `from button`.
  - Falta: gravar, deixar o log da COM5 rodando e, a cada conversa não
    pedida, ver a origem. `wake` → olhar a média do `Detected "Nexo"`
    (o modelo em uso é o anterior, sem ROC medida para o cutoff 0,90);
    `button` → pulso do CH343 no GPIO0; conversa longa com várias respostas
    → resposta à TV ou a outra pessoa na escuta que reabre após cada fala.
  - Log no cartão (22/11, pedido do usuário): `memory/talk_log` grava
    `conversas.log` (log de tamanho fixo de 64 KB, recomeça quando enche)
    com uma linha por boot (razão do reset), por disparo do "Nexo" (média,
    aceito ou ignorado por ser a voz do robô) e por início e fim de
    conversa com a origem, data e hora (ou só o uptime sem relógio). Linhas
    em `core/nb_talk_log` (host-test `test_talk_log`). O wake word agora
    marca a conversa como BOOT e lembrete (`MicroWakeWord::SetDetectionSink`),
    então conectando sem marca virou `unmarked` em vez de ser chamado de
    `wake`: é o caso a investigar junto com `server` sem `wake` logo antes.
    Painel web: cartão "Conversas" (ver e baixar, rota `/api/talk-log`).
  - Evidências por conversa (22/11): o log virou linha do tempo. Cada
    pedido traz o que mediu: `wake` com média, nível do mic e o que o robô
    fazia; `button` com a duração do clique (pulso do CH343 no GPIO0 dá
    poucos ms) e o estado; `reminder` com o texto. Dentro da conversa,
    `heard` (o que o servidor reconheceu, via `FaceDisplay::SetChatSink`),
    `said` (primeira frase de cada resposta), `system` (status e erros) e
    `close` (fechamento por silêncio do `ListenTimeout`). Dois arquivos
    de 64 KB se revezam (`conversas.log`, `conversas_2.log`): quando um
    enche, o outro é limpo e assume, e o painel junta os dois em ordem.
    Validado na placa: `boot`, `system`, `wake` (238 e 253/255), `button`
    (55 ms), `heard`/`said`, `close` (15 s) e `end` em conversas reais.
  - Histórico no console (22/11): ao abrir o cartão no boot, o `TalkLog`
    escreve as últimas 80 linhas (`TalkLog: | ...`), então um reset pela
    COM5 mostra o histórico sem painel nem cartão.
  - Conversas "sozinhas" explicadas (22/11): duas foram wake word falso
    com fala no ambiente (230 e 238/255, corte 229), e nas duas o servidor
    "ouviu" "Obrigado."; um chamado real deu 253. Corte subiu para 240
    (`wake/micro_wake_word.cc`), confirmado no boot (`cutoff 240/255`).
    Falta: ver se o "Nexo" falado de longe ou baixo ainda passa de 240.
  - Painel sobe na hora (22/11): pedido no meio da conversa, o servidor
    esperava o robô ficar ocioso e a página parecia inacessível enquanto
    o usuário seguia falando. Agora `PanelServer::Open` inicia direto
    (`555afd5`). Falta: abrir a página no meio de uma conversa e ver se o
    áudio não engasga.
- [~] **Conversa sem resposta fecha em 15 s** (D-035, `core/nb_listen_idle`,
  casca `behavior/listen_timeout`): escutando sem mudança no VAD por
  `NB3_LISTEN_SILENCE_S`, o robô fecha o canal (log `ListenTimeout: No voice
  for 15 s`). Antes o servidor levava ~70 s e se despedia. 7 host-tests
  (`test_listen_idle`); firmware compilado, não gravado.
  - Falta: ver na placa se o VAD fica quieto no silêncio com as ventoinhas
    (se ficar preso em voz, nada muda) e se não corta quem pensa antes de
    responder.
- [x] **`fetch_repos.py` aceita mudança extra no upstream**: agora monta em
  índices git descartáveis a árvore esperada (tag + patch) e a real (com
  staged, não staged e não versionados; ignorados ficam de fora) e exige o
  mesmo hash, sem tocar no checkout; a falha lista os caminhos diferentes.
  7 testes com repositórios locais (`tests/test_fetch_repos.py`, no CI):
  árvore limpa, patch aplicado, edição extra, edição dentro de arquivo do
  patch, arquivo staged/não versionado, patch incompatível e tag errada.
  Na árvore real do xiaozhi: "patch already applied".
- [x] **Falha de `xTaskCreate` silenciosa**: touch, luzes do corpo e as
  duas bancadas (motion, cortes) conferem `pdPASS` e registram a falha.
- [x] **C17 explícito no build do firmware**: os `.c` do NB3 (os núcleos)
  recebem `-std=c17` depois do `-std=gnu23` do IDF, que perde; o C++ e o
  upstream ficam como estão. Confirmado no `compile_commands.json`.
- [~] **AEC com referência por software** (D-021): as callbacks de DMA do
  I2S guardam o que vai para o alto-falante (`on_sent`, antes do buffer ser
  zerado) e contam o que o mic capturou; `core/nb_spk_ref` alinha as duas
  pontas pelos contadores (mesmo clock, I2S duplex) com 5 ms de atraso da referência
  e entrega `[mic, ref]` ao AFE (`input_reference`). Com
  `CONFIG_USE_DEVICE_AEC` o xiaozhi entra no modo realtime: AEC do esp-sr
  (`FD_LOW_COST`, NLP agressivo) e o servidor corta a fala quando o usuário
  fala por cima. Proteção contra a própria voz: o texto de cada frase que o
  robô começa a dizer passa pelo `nb_wake_text_mentions`; se cita "Nexo",
  detecções ficam ignoradas até 1,5 s depois de uma frase sem o nome.
  10 host-tests do alinhador e 1 do texto. Na placa: AFE com 2 canais
  (1 mic, 1 referência), ~80 KB de SRAM livre, CPU 36–57% ociosa em
  conversa. Validado (2026-10-30): o robô disse o próprio nome 50 vezes sem
  se acordar; numa conversa de 2 sessões nenhuma fala do robô voltou
  transcrita como do usuário, e houve falas do robô cortadas em menos de 1 s
  seguidas da fala do usuário. Falta ver: interrupção deliberada no meio de
  uma resposta longa, volume alto e distância; medir o atraso real da
  referência: a auditoria mostrou que o parâmetro atrasa a referência, não
  fornece a folga causal antes atribuída a ele. Calibração física pendente.
- [~] **Interromper só com voz, não com ruído** (D-022): com o AEC, ruídos
  (batidas, palmas) cortavam a resposta, porque o servidor para ao ouvir
  qualquer coisa. `core/nb_barge_gate` segura o áudio do mic enquanto o
  robô fala até o VAD marcar 300 ms seguidos de fala; ao abrir, manda
  também os ~540 ms guardados, para o servidor ouvir a frase inteira;
  fecha após 1 s sem fala. VAD trocado de WebRTC para VADNet1 (o script de
  assets do xiaozhi passou a empacotar o modelo). Casca em
  `voice/barge_in_filter`, ligada no AFE e armada pelo `Application` só em
  speaking no modo realtime. 8 host-tests. Na placa: SRAM livre ~58 KB em
  conversa (era ~80 KB), CPU 33–42% ociosa. Teste (2026-10-30): nenhum
  ruído chegou a ser marcado como fala; o portão abriu em quase toda
  resposta, 0,3 a 1,7 s depois do robô começar a falar, sem que o
  servidor cortasse (provável eco residual que o VADNet chama de fala), e
  conversa de outras pessoas ao fundo ainda interrompe. Falta: medir o
  nível do som que abre o portão (eco, voz ao fundo, voz perto) e exigir um
  nível mínimo.
- [~] **IMU na base: BMI270** (D-030, no lugar do GY-521 de D-019), para
  pegar, sacudir, deitar e queda. Ligado em 14/11 (SDA 4, SCL 5, INT1 1, ADD
  em GND, CS em 3,3 V); a sonda de boot (`imu/imu_probe`) acha o 0x68 com
  chip id 0x24. Na montagem, SCL encostou no GND e depois SDA/SCL saíram
  trocados; a sonda mostra o nível das linhas e testa os pinos invertidos.
  Driver em 14/11: `components/nb_bmi270` compila a BMI270_SensorAPI
  v2.113.0 (tag em `repos.json`), `imu/imu_service` sobe a configuração da
  Bosch (~234 ms) e lê aceleração e giro a 50 Hz, e o núcleo `core/nb_imu`
  (host-test `test_imu`) gera pegar, pousar, deitar, levantar, sacudir e
  queda livre, aprendendo o "em pé" no primeiro repouso. Na placa saíram
  certos pegar, pousar, sacudir, deitar (88°) e levantar (0°); batida na
  mesa não conta. No árbitro (`core/nb_body` + `behavior/body_modifier`):
  deitar dorme (só a partir do repouso, nunca corta conversa), pegar ou
  levantar acorda (pegado dormindo faz cara de surpresa, acordado de
  curiosidade), sacudir faz tontura por 2,5 s e queda livre faz susto, como
  reflexo. Validado na placa: deitar → dorme, pegar → acorda, duas vezes.
  A sacudida forte dava queda livre falsa no vale de cada balanço; agora a
  queda é ignorada até 400 ms depois de um pico. Falta: queda real no
  travesseiro, deitar de novo depois de pegar deitado, e ver se pousar na
  mão parada dispara à toa. O "em pé" é aprendido no primeiro repouso:
  ligar o robô deitado inverte a referência. Na cabeça fica fora, por causa
  da vibração dos servos.
- [ ] **Ferramentas MCP novas** (nenhuma escrita; toda escrita passa pelo
  árbitro e, no movimento, pelo `motion_safety`):
  - leitura: `self.device.status` **[feito, `mcp/device_tools`]** (conexão,
    estado, energia, tédio, cartão, uptime, motivo do último reset, memória
    livre; validado por voz em 04/11: respondeu se estava conectado e há quanto
    tempo estava ligado; a primeira versão reiniciava a placa por um lambda que
    guardava por referência o texto do motivo do reset, corrigido capturando por
    valor), `self.network.status` **[feito, `mcp/network_tools`, 17/11; falta
    validar por voz]** (sinal, última queda e causa, teste dos servidores),
    `self.device.diagnostics` (CPU, fps, servos, toque),
    `self.clock.get`, `self.memory.stats`;
  - luz: `self.leds.set` (cor e efeito por tempo limitado) e
    **`self.leds.set_brightness`** (potência dos LEDs de humor, hoje fixa em
    6/255 em `MOOD_LED_MAX_BRIGHTNESS`; a ferramenta mexe dentro de um teto
    duro no firmware e a descrição diz à IA que o teto existe);
  - comportamento: `self.personality.get/set` (dentro das faixas do leitor
    do `.ini`, com limite por janela), `self.mode.set` (quieto, não perturbe
    com prazo, dormir), `self.energy.set`;
  - expressão: `self.sound.play` (sons do cartão por nome),
    `self.banner.show`, `self.gaze.set`;
  - agenda: recorrência e `snooze` em `self.reminder`;
  - manutenção: `self.device.reboot`, só com confirmação do usuário.
  Ordem sugerida: `device.status`, `sound.play`, `leds.set_brightness`.
  Falta decidir: o teto duro do brilho, se o brilho vale só até o reinício ou
  fica guardado, e o que a IA pode mudar sozinha na personalidade.
- [x] **Painel web sob demanda** (D-027; commits 2b0c36c, a53e742, 8c9cd38): núcleos
  C17 `nb_panel_files`, `nb_panel_auth`, `nb_led_settings` com host-test; casca
  `web/panel_server`, ferramentas `self.panel.open/close`, `self.sound.play`.
  Validado na placa em 04/11: abre por voz, diz o código em voz alta (também
  fica na tela por 60 s), o servidor só sobe com o robô parado (a voz picotava),
  volume, LEDs, arquivos, envio de `.ogg` e estado funcionam. Teto de brilho 96
  confirmado pelo dono.
- [ ] Mensagens de status que hoje só vão para o log (conexão, verificação de
  versão): decidir se alguma merece aparecer no NB3.
- [ ] Workspace do VS Code compila só quando a instalação do IDF 6.1 no EIM
  incluir o alvo `esp32s3` (hoje só tem `esp32p4`; o CLAUDE.md contorna).

## Riscos

Ver [docs/README.md](README.md#riscos-em-aberto): qualidade do mic I2S,
mic único sem AEC, privacidade e dependência do xiaozhi.me.

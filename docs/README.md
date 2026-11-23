# Documentação — NoiseBot v3

Documentação curta por regra: cada decisão cabe em meia página, e o roadmap
cabe em uma.

## Decisões registradas

| # | Decisão | Motivo |
|---|---|---|
| D-001 | A **conversa** é do **xiaozhi.me** (nuvem) | ASR, LLM, TTS e persona prontos; robô sempre online e sem setup. Humor, personalidade e memória do corpo ficam no dispositivo (D-010) |
| D-002 | **Nenhum serviço local** — nada roda fora do robô e da nuvem | o robô é um aparelho: liga na tomada e funciona |
| D-003 | Hardware base **Waveshare ESP32-S3-DEV-KIT N32R16V** + display ST7789 2", INMP441 + MAX98357, servos SCS0009, WS2812, toque, microSD | 32 MB flash e 16 MB PSRAM folgados para xiaozhi + face; GPIOs livres para UART de servos, LEDs, toque, I2C e SD; INMP441 + MAX98357 já suportados pelo xiaozhi. CoreS3 fica como upgrade opcional (AEC, touch, bateria) |
| D-004 | **Servos de barramento com feedback** (Feetech SCS) | safety usa carga e temperatura reais, não proxy de corrente |
| D-005 | **ESP-IDF v6.1** (fallback v6.0.1) | SDK recomendado e usado no CI do xiaozhi v2.5.2; v6.0.1 é o mínimo do upstream e entra só se a build falhar no 6.1 |
| D-006 | xiaozhi **v2.5.2** por **tag fixa + patch**, sem fork | release estável mais recente (2026-10-11), construída com IDF 6.1.0; upstream intacto e mudanças auditáveis num arquivo |
| D-007 | Comportamentos como **modifiers** sobre **núcleos C puros**, com **árbitro** | composição no estilo StackChan, com lógica testável no host e um único escritor por saída |
| D-008 | **`motion_safety` obrigatório** sob toda escrita de servo | veto absoluto: FAULT pegajoso por stall, temperatura, heartbeat ou brownout |
| D-009 | Processo leve: roadmap de uma página, decisões de meia página, commits pequenos, CI com testes | energia vai para o robô, não para a burocracia |
| D-010 | **Vida própria no ESP32**: humor contínuo, temperamento, estados comportamentais, reflexos e iniciativa no firmware; memória de médio e longo prazo no **microSD**, acessível pelo firmware e por MCP. O xiaozhi segue dono da conversa e dos estados operacionais | recupera a autonomia do Noise (v2) sem serviço no PC; o SD armazena, o ESP32 executa a lógica. Spec: [VIDA.md](VIDA.md) |
| D-011 | **Face V2**: olhos sólidos em formas (cápsula, crescente, meia-lua inclinada, círculo), gesto forte na entrada e permanência calma, um overlay por vez (barras de áudio, balão de fala, mãos desenhadas pelo usuário, corações, bochechas). Só os estados que já existem entram agora | a face de keyframes herdada do NB2 não distinguia humor de reação nem carinhoso de feliz; a V2 foi desenhada e animada em canvas antes do código. Spec: [FACE.md](FACE.md) |
| D-012 | **Formatos no microSD**: configuração editada por pessoas em **INI** (`personalidade.ini`); dados gravados pelo robô em **JSON** com versão de esquema, dentro de slots e quadros com CRC32 | INI tolera erro de digitação linha a linha e aceita comentário; um JSON quebrado à mão invalidaria o arquivo inteiro. Para dados do robô, o CRC dá a integridade e o JSON dá leitura no PC (depuração, conferir o esquecimento) sem custo relevante no volume pequeno; o cJSON já vem com o xiaozhi |
| D-013 | **Arcos com desfecho, energia e iniciativa** como modifiers: arcos (birra e perdão, reconciliação, procura) levam a valência a um ponto em vez de somar; energia segue a hora do dia e o robô dorme com energia baixa e silêncio; "pensar sozinho" dosado pela iniciativa da personalidade | comportamento com começo, meio e fim lê como intenção, não como ruído; levar a valência a um ponto evitou arcos que se anulavam ou voltavam bravos. Spec: [VIDA.md](VIDA.md) §3 |
| D-014 | **Personalidade ajustada pela rotina como função pura dos hábitos**: nada é gravado além das contagens consolidadas; o `.ini` segue sendo a base, o deslocamento é limitado (±0,10 de temperamento, ±0,15 de iniciativa), pleno só após 14 dias e desligável por `adaptation` | o robô muda devagar com o uso sem o arquivo do usuário ser reescrito e sem o deslocamento poder se acumular sem limite |
| D-015 | **Cabeça segue o olhar da face, a IA vem primeiro**: a cabeça acompanha parte do olhar autônomo, mas pedido da IA a congela por 6 s e "solta" a deixa solta até a IA mexer de novo; limites provisórios no safety até a calibração com a cabeça montada | a cabeça nunca briga com um comando explícito; nada se move fora do veto do `motion_safety` (D-008) |
| D-016 | **Redesenho parcial da face**: o mesmo código de desenho roda em modo gravação (`Recorder`) e dá a caixa e o hash de cada quadro, por parte (olhos, ícone técnico, atividade, gesto, tontura); só a união da caixa anterior com a atual das partes que mudaram é invalidada, e a face inteira a cada 10 s | uma lista de caixas à mão por elemento envelheceria a cada overlay novo; gravar o próprio desenho não pode divergir dele. Em repouso: ~15 → ~21 fps e CPU do LVGL ~37% → ~18%. Validado na tela |
| D-017 | **Lembretes locais e modo offline explícito**: lembretes (até 16) na NVS, com hora de parede quando sincronizada; ao tocar sem nuvem, bipe, face, banner e aceno; `nb_link` distingue sem Wi-Fi de sem servidor e avisa no banner | o que é local não pode depender da nuvem; o robô precisa dizer que está sem internet em vez de parecer travado |
| D-018 | **Sons de aviso embutidos, substituíveis pelo cartão**: OGG Opus de até 64 KB em `noise/sons/` substitui o som embutido de lembrete, sem internet, conectado e parada de segurança; lidos na montagem e mantidos em memória | o aviso nunca espera o cartão, e o usuário personaliza sem recompilar |
| D-019 | **GY-521 na base do robô, não na cabeça**, para detectar pegar, sacudir, deitar e queda; segundo microfone só quando o corpo definir a geometria. Pinos escolhidos (ainda não montados nem no `config.h`): GY-521 no I2C 4/5 com INT no 1; 2º mic no mesmo barramento I2S, sem pino novo | na base, o sinal não leva a vibração dos servos, então os eventos são legíveis; na cabeça misturaria a aceleração do movimento. Um segundo mic do mesmo lote de INMP441 repetiria o ruído medido na etapa 0, e a direção do som só faz sentido com distância fixa entre mics |
| D-020 | **Wake word "Nexo" com microWakeWord** (TFLite Micro), como terceiro detector do AFE do xiaozhi, alimentado com o áudio já processado; WakeNet "Jarvis" fica de reserva por Kconfig (`NB3_MICRO_WAKE_WORD`) e assume se o modelo não carregar. Features pelo frontend do `pymicro-features` por tag; decisão (média de 5 probabilidades, cutoff, aquecimento) em núcleo C17 | o WakeNet só traz palavras prontas, e "Nexo" é o nome do robô. Usar o mesmo código de features do treino garante que o modelo veja na placa o que viu no treino. "Nexo" sozinho é palavra comum em PT-BR ("sem nexo"): o modelo atual, treinado só com vozes sintéticas e negativos em inglês, é para validar o caminho; retreinar com negativos em PT-BR |
| D-021 | **AEC do esp-sr com referência do alto-falante por software**: as callbacks de DMA do I2S copiam o que sai para o amplificador e o alinhamento com o mic é feito por contadores de amostras (núcleo C17 `nb_spk_ref`); liga o modo realtime do xiaozhi (`CONFIG_USE_DEVICE_AEC`). O wake word ignora detecções enquanto o robô diz o próprio nome, pelo texto da frase | mic e amplificador estão no mesmo I2S duplex, com o mesmo clock, então o atraso entre o que sai e o que volta é fixo e dispensa codec com loopback. Sem AEC não dá para interromper o robô falando. O filtro pelo texto custa uma comparação e cobre o caso que o AEC deixa passar |
| D-022 | **Durante a fala do robô, o gate exige 300 ms de VAD positivo com média ≥ −24 dBFS para abrir**, enviando o pré-áudio guardado. Aberto, renova o hold de ~1 s após 180 ms consecutivos com VAD e nível ≥ −25 dBFS; no fim do playback, a liberação do pré-áudio exige dois quadros de voz junto à transição. Usa VADNet1 e núcleo C17 `nb_barge_gate` | Reduz interrupções por eco e ruído no realtime. Os limiares e a preservação de fala curta ainda exigem validação em hardware; um evento acústico pode ocupar dois quadros. VADNet1 consome ~20 KB de SRAM e modelo de 285 KB nos assets |
| D-023 | **Direção implementada (etapas 0 a 5 feitas; etapa 6 fechada: verificada pelo dono, sem contagem de avaliadores nem tempos registrados):** simplificar a face em seis famílias visuais, preservar os 15 nomes públicos e compor atividade, gesto e condição técnica em três canais após o árbitro. Bravo fica vermelho durante toda a expressão visível; atividade usa ciano e aviso técnico usa âmbar | [Plano revisado de face](PLANO-FACE-E-COMPORTAMENTO-2026-11-02.md). Remover as 15 tabelas de keyframes independentes; corrigir primeiro o slot de safety. Validar galeria, leitura e desempenho antes da entrega. Não inclui novos movimentos de cabeça, rituais ou iniciativa |
| D-024 | **AEC do dispositivo desligado** (`CONFIG_USE_DEVICE_AEC=n`), suspendendo D-021 e D-022: o robô termina a frase com o microfone fechado (escuta "auto" do xiaozhi) e interromper exige o botão BOOT | Com AEC e escuta realtime, a fala do usuário chegava ao servidor em pedaços. Perde-se a interrupção por voz. O código de D-021 e D-022 continua no repositório, atrás do Kconfig; religar exige repetir a validação de áudio |
| D-025 | **Ponte de pausas curtas** (`CONFIG_NB3_GAP_BRIDGE_MS`, 700 ms): com o AEC desligado, depois que a pessoa fala, o uplink segura os quadros que o VAD chama de silêncio por até 700 ms e envia 300 ms de pré-áudio quando a voz volta; silêncio maior é enviado ao vivo. Núcleo C17 `nb_gap_bridge`; patch pequeno no `afe_audio_engine`. **Experimento, a validar na placa** | O servidor encerra o turno por um silêncio próprio e um respiro entre frases corta a pergunta; o cliente não tem limite de silêncio para ajustar (xiaozhi v2.5.2 e o StackChan v2.2.4 também não). Custo: cada resposta chega até 700 ms depois. Desligar com 0. Não sabemos se o servidor mede o silêncio pelo áudio recebido ou pelo relógio |
| D-026 | **"Nexo" só abre o microfone** (`CONFIG_SEND_WAKE_WORD_DATA=n`): o firmware não avisa o servidor da ativação, toca o som curto e começa a escutar | Avisado, o servidor respondia ao próprio nome e o turno fechava em cerca de 415 ms, perdendo a frase dita em seguida. Medido em 03/11: 7 de 7 ativações sem resposta ao nome. Custo: o "Nexo" entra no texto enviado e às vezes confunde a resposta; não medimos se o som curto atrapalha a frase colada |
| D-027 | **Painel web sob demanda** (`web/panel_server`): volume, LEDs (liga/desliga, brilho, cor), arquivos do cartão e estado, pelo navegador na mesma rede. Abre só por voz (`self.panel.open`), mostra endereço e código de 6 dígitos na tela do robô, fecha por inatividade (5 min), por 5 códigos errados ou quando uma conversa começa. Só `sons/*.ogg` (até 64 KB) pode ser enviado ou apagado; `personalidade.ini` e as memórias ficam só leitura. Teto de brilho dos LEDs 96/255 (padrão segue 6) | Trocar sons sem tirar o cartão. HTTP sem TLS: o código protege contra outros aparelhos da rede, não contra quem escuta o tráfego. Aberto, o servidor custa cerca de 17 KB de SRAM interna (46 KB livres medidos), por isso não fica ligado. O teto 96 (~45 mA nos 2 LEDs; ~90 mA com os 4 de 14/11) confirmado pelo dono em 04/11 |
| D-028 | **Tela da cabeça: JD9853 2,01" 240x296** (sem touch), deitada, no lugar da ST7789 2". Desenho pelo painel ST7789 do IDF (o JD9853 fala os comandos padrão de janela e escrita) com a sequência de fábrica do JD9853 enviada pelo panel IO no lugar do `esp_lcd_panel_init`, que mandaria registradores só do ST7789. RST no 13 e backlight em PWM no 9, pelo backlight do xiaozhi. Sem inversão de cor e sem deslocamento de janela, conferidos na tela em 13/11. SPI em 80 MHz (imagem limpa na bancada; com o robô parado o fps não muda e o LVGL cai de ~18% para ~14% de CPU), a revalidar com o cabo do pan-tilt | cantos arredondados e borda menor para a cabeça; a tabela de fábrica veio do driver aberto `mydazy/esp_lcd_jd9853` (painel de 240 de largura), copiada no repositório em vez de trazer o componente, que é para 240x284. Os pinos de tela são os IOMUX do SPI2, o que permite passar de 40 MHz |
| D-029 | **Supressão de ruído WebRTC no AFE** (`NB3_AFE_NS`, padrão WebRTC; nsnet2 e desligada como alternativas), antes do VAD, do wake word e do áudio enviado ao servidor | O robô fica ao lado do PC: as ventoinhas põem o piso em −36 dBFS na faixa da voz, e o servidor entendia mal (frase repetida 3 vezes). Medido em 14/11 na mesma gravação: piso −36 → −54 dBFS, voz −1 a −3 dB, voz acima do ruído 10–14 → 26–33 dB; conversa entendida de primeira e "Nexo" seguiu acordando. WebRTC é leve e bom em ruído constante; nsnet2 fica para ruído variável, se fizer falta |
| D-030 | **BMI270 no lugar do GY-521 (MPU-6050)** na base, nos mesmos pinos de D-019: I2C 4/5, INT1 no 1, endereço 0x68 (ADD em GND); CS preso em 3,3 V | Chegou o BMI270 e o MPU-6050 não foi montado. O BMI270 detecta movimento, ausência de movimento e gestos no próprio chip e avisa pelo INT1, o que pode acordar o núcleo de eventos sem ler o sensor o tempo todo. Custo: a configuração da Bosch (~8 KB) precisa ser enviada a cada boot. O CS preso em alto evita que o chip entre em SPI. Sonda de boot (`imu/imu_probe`) confirmou chip id 0x24 em 14/11 |
| D-031 | **Eletrônica em duas placas: cérebro na cabeça, energia na base.** Cabeça: ESP32-S3 em módulo (WROOM-1 N16R8, no lugar do DevKit), tela e câmera em fita (câmera OV2640; tela a definir), microfone, expansor de I/O e USB-C. Base: bateria e carga, boost e barramento dos servos, amplificador e falante, periféricos lentos (microcontrolador CH32V003, VL53, toque do corpo). Pelo pescoço passam só sinais lentos (alimentação, I2C, servos, I2S, EN do ESP). Divisão de periféricos revista em D-034 | A placa-mãe única com o DevKit ficou densa demais para rotear. A câmera vai na cabeça e o barramento paralelo dela não atravessa o pan-tilt, então o ESP vai junto; o ruído do boost dos servos fica longe do microfone, da antena e da câmera. Os esquemas da StackChan/CoreS3 servem de referência de circuito, não de disposição |
| D-032 | **Boost e chave dos servos revistos contra o esquema oficial da base da StackChan:** ILIM do TPS61088 em 270k (4,4 A de pico típico, ~3,1 A mínimo, pela fórmula PFM ILIM = 1.190.000/R); chave do VM com DMP3013SFV (12 A, 9,5 mΩ) no lugar do AO3401A; INA226 (0x40, shunt 10 mΩ) medindo a corrente dos servos, com ALERT na trava de falha (estado lido pelo CH32V003, D-034). Corte do VM sem depender do firmware: trava de falha em flip-flop (74LVC1G74) que força VM_EN baixo, armada pelo ALERT do INA226, pelo EN do ESP baixo (ligar, botão, supervisor) e no boot, e liberada só por pulso explícito do firmware (FAULT pegajoso em hardware); watchdog externo TPS3828 (1,6 s) derruba o EN do ESP se o firmware parar de alimentá-lo, o que cobre pânico e reset por software, que não mexem no EN; o microcontrolador da base derruba VM_EN quando o EN cai; PTC de 2 A como reserva lenta contra curto | A anotação antiga dava 6,7 A para 82k, mas pela fórmula do TPS61088 82k dá ~14,5 A, acima do que a proteção da bateria aguenta. A StackChan também mede corrente com o INA226; aqui ele alimenta o `motion_safety` (servo travado vira FAULT). O `motion_safety` não pode ser a única barreira: reset, I2C travado ou curto também têm de cortar os servos. Falta conferir o stall dos dois SCS0009 e a corrente de disparo da proteção da bateria contra o limite e o PTC |
| D-033 | **Pinos da placa da cabeça (WROOM-1 N16R8, todos os 33 GPIOs livres usados; revisto com D-034):** câmera Y2 1 · Y3 2 · Y4 44 · Y5 38 · Y6 47 · Y7 48 · Y8 14 · Y9 15 · PCLK 16 · VSYNC 6 · HREF 8, XCLK por oscilador de 20 MHz (sem GPIO); tela CS 10 · MOSI 11 · SCLK 12 · DC 45 · BL 21; microSD no mesmo SPI com MISO 13 · CS 43; I2C 4/5; I2S BCLK 40 · WS 41 · mics 39 · amplificador 42; servos TX 17 · RX 18; porta B 3/9; porta C RX 7 · TX 46; BOOT 0; USB 19/20. No AW9523B (0x58): resets da tela, do toque e da câmera, power-down e clock da câmera, 5 V das portas (P1) e as interrupções do toque, luz, RTC e IMU (P0, por polling) | Mantém os pinos do firmware atual onde dá (I2C, I2S, servos, SPI da tela). Straps só onde não há pull-up externo nem módulo externo puxando: 45 (tensão da flash) no DC da tela, 46 no TX da porta C (saída do ESP), 0 só no BOOT; 3 na porta B só pesa com o eFuse de JTAG gravado. TXD0 (43) vira CS do microSD porque o log da ROM só mexe no CS com o clock parado; RXD0 (44) é entrada da câmera. Log passa a sair pelo USB nativo. Botão, LEDs e interrupções saíram dos GPIOs para abrir as portas B e C |
| D-034 | **Divisão no modelo da StackChan, sem IR e NFC:** portas A (I2C), B (GPIO/ADC) e C (UART) na cabeça, Grove com 5 V próprio (MT3608 + chave TPS2051C, ligados pelo AW9523B); dois microfones ICS-43434 em estéreo no mesmo DOUT; IMU de 9 eixos (BMI270 0x68 + BMM150 0x10), sensor de luz e proximidade LTR-553ALS-WA (0x23) e RTC PCF8563T (0x51, equivalente ao BM8563) na cabeça. Na base, um CH32V003 (I2C escravo 0x24, no papel do PY32 da StackChan) no lugar do MCP23017: LEDs WS2812 pelo SPI, botões, estado do carregador, VM_EN, liberação da trava, alimentação do watchdog só a pedido do ESP, SD do amplificador, XSHUT dos VL53 e o EN do ESP (lê e segura a cabeça em reset com o robô desligado). Toque do corpo em 3 áreas por AT42QT1070 (0x1B). VL53 em 0x29/0x2A/0x2B (0x30 é da câmera). Alto-falante continua na base. A placa de portas fica só com o USB-C de carga | A StackChan tem tudo o que o NB3 tem e ainda 3 portas livres porque tira dos GPIOs do ESP o que é lento (botão, backlight e energia no PMIC, interrupções no expansor, LEDs e toque no microcontrolador da base). A IMU na cabeça detecta queda e levantar pela aceleração, como na StackChan. Custo: um segundo firmware, pequeno, no CH32V003; o corte em hardware dos servos (D-032) não depende dele. IR e NFC ficaram de fora por não terem uso no robô |
| D-035 | **Escuta em silêncio fecha no dispositivo** (`NB3_LISTEN_SILENCE_S`, padrão 15 s; 0 devolve ao servidor): escutando, se o VAD local fica sem mudar por esse tempo, o robô fecha o canal e volta ao repouso. Núcleo C17 `nb_listen_idle` | Depois de cada resposta o robô volta a escutar e só o xiaozhi.me encerrava, após ~70 s de silêncio e uma despedida (medido em 20/11). Qualquer mudança no VAD reinicia a contagem, então fala e espera da resposta seguram o turno; VAD preso em voz por ruído nunca dispara e deixa o servidor fechar como antes |
| D-036 | **Busca na web no próprio robô:** ferramenta MCP `self.web.search` chama a API do Tavily (`POST /search`, `basic`, até 5 resultados, `include_answer`) por HTTPS direto do ESP32, sem serviço no PC. Chave `NB3_TAVILY_API_KEY` em `firmware/.env` (no `.gitignore`), compilada só em `mcp/web_search_tools.cc`; sem chave a ferramenta não é oferecida. Núcleo C17 `nb_web_search` monta o pedido e reduz a resposta a resumo + título, site e trecho curtos | O xiaozhi.me só aceita MCP externo por uma ponte rodando em algum computador; no dispositivo a busca funciona com o PC desligado, como no Troko (mesma base xiaozhi + IDF 6.1). TLS já usa PSRAM e o pacote completo de certificados. Custo: a chave fica dentro do `.bin` (não compartilhar) e trocá-la pede novo build; a ferramenta roda no loop principal do xiaozhi, que fica parado durante a busca (tempo limite de 6 s). Falta medir esse tempo e a memória interna na placa |
| D-037 | **Tela de boot "Ruído vira sinal · Sintonia"** (mockup em `docs/design/boot-2026-11-23/`): a tela parte do preto, sem chuvisco. ~1.400 grãos de luz acendem espalhados pela tela, cada um só um instante antes de voar, e voam em curva até um pixel do nome com as cópias vermelha, verde e azul separadas, que se juntam no pouso. Alguns grãos tremem antes de travar. O nome entra com um último desalinhamento de cor que se fecha, e uma onda fina sai dele. Depois vêm o reflexo e um acorde curto; o nome estica um pouco, se achata numa linha, e a linha se parte e abre nos olhos do avatar. Quatro pontos embaixo seguem as etapas reais (tela, motion_safety, Wi-Fi, servidor), e os olhos só abrem com o servidor pronto. Os quadros da montagem são renderizados no PC e tocados da flash; o final é o avatar ao vivo, pelo árbitro | Escolhida pelo dono entre cinco conceitos e várias versões; ele descartou o chuvisco, o chiado, a versão com foco e ponteiro e a Sinapse em globo. Liga o nome do projeto (ruído) ao robô. Quadros prontos porque os grãos ao vivo são pesados demais (a tela cheia já leva ~31 ms só no SPI); sem chuvisco os quadros são quase todos pretos e comprimem bem. Tamanho na flash e fps ainda são estimativas |

Cada decisão nova entra nesta tabela; se precisar de mais contexto, ganha um
arquivo `D-XXX-<nome>.md` com contexto, decisão e consequências.

## Hardware

Placa: Waveshare ESP32-S3-DEV-KIT N32R16V (módulo WROOM-2, flash e PSRAM
octais).

| Módulo | Sinal → GPIO | Periférico |
|---|---|---|
| Display JD9853 2,01" 240x296 | CS 10 · MOSI 11 · SCLK 12 · DC 14 · RST 13 · BL 9 (PWM) | SPI2 (IOMUX) + `ledc` |
| Áudio (ICS-43434 + MAX98357) | Mic DOUT 39 · BCLK 40 · LRCL 41 · SEL em GND · Spk DIN 42 | `i2s_std` duplex |
| Servos SCS0009 (FE-TTLinker) | TX 17 · RX 18 | `uart` |
| WS2812 externos (4, dois de cada lado, em cadeia) | 21 | `rmt` |
| LED onboard (WS2812) | 38 | `rmt` |
| Toque corporal | 2 (TOUCH2) | touch sensor |
| I2C de expansão | SDA 4 · SCL 5 | `i2c_master` |
| BMI270 na base | SDA 4 · SCL 5 (I2C de expansão) · INT1 1 · ADD em GND (0x68) · CS em 3,3 V · VCC 3,3 V | `i2c_master` + `gpio` |
| 2º mic INMP441 (planejado) | sem pino novo: mesmo DIN 39, BCLK 40 e WS 41, no outro slot (L/R em 3,3 V) | `i2s_std` |
| microSD externo | D0 6 · CLK 15 · CMD 16 | SDMMC 1-bit |

Cuidados:

- **GPIO47/48 são domínio 1.8 V** neste módulo: nunca recebem lógica 3.3 V.
- GPIO35–37 ligados à PSRAM octal e GPIO33/34 não expostos: indisponíveis.
- GPIO0 e GPIO45/46 são straps (46 nunca com sinal idle-HIGH); 43/44 console,
  19/20 USB nativo.
- Livres e seguros para o próximo periférico: 1, 7 e 8 (9 e 13 foram para a tela). Evitar 3
  (strap de JTAG), além de 0, 45 e 46 (straps). O GY-521 usa 1 só para a
  interrupção, opcional; o módulo já traz pull-ups de I2C, então não se
  soma resistor na placa.
- Boards de referência do xiaozhi usam 47/48 para LED/botão: a board NB3 não
  herda esses pinos.

## Resultado da etapa 0 (2026-10-25)

xiaozhi v2.5.2 com a board NB3, ativado no xiaozhi.me.

- **Conversa em PT-BR:** entende bem e responde rápido. Gate de PT-BR aprovado.
- **Wake word:** "Jarvis" (a padrão em chinês não é pronunciável para nós);
  depois trocada por "Nexo" (D-020).
- **Alcance do mic:** só funciona de perto. Os módulos INMP441 em mãos têm
  piso de ruído de cerca de −40 dBFS em silêncio, uns 40 dB acima do
  esperado para um INMP441 genuíno. Três módulos deram o mesmo nível em duas
  placas (Waveshare e Freenove), com firmware xiaozhi e com firmware mínimo,
  nos pinos 39, 13 e 14, com fios novos, alimentação direta, capacitor,
  amplificador desconectado e mic vedado. Causa: lote de mic ruim. Ganho
  digital não ajuda, porque sobe o ruído junto com a voz; fica em 0 dB.
- **Revisto em 14/11:** com um ICS-43434 no lugar, o piso perto do PC foi o
  mesmo (−34 dBFS) e caiu para −43 dBFS em outro quarto; a wake word passou
  a funcionar a ~4 m. O ruído medido aqui era, ao menos em boa parte, das
  ventoinhas do PC, então "lote ruim" não está provado (ROADMAP, etapa 0).

## Riscos em aberto

- **Mic I2S de qualidade** — ver resultado da etapa 0; o alcance depende de
  um mic com piso de ruído normal.
- **Mic único com AEC por software** (D-021, desligado por D-024) — se for
  religado, depende do alinhamento por contadores do I2S; se o corpo trouxer
  eco forte ou o atraso variar, o codec com loopback ou o CoreS3 são o upgrade.
- **Privacidade** — áudio e conversas trafegam pelos servidores do xiaozhi.me;
  a memória local fica em claro no microSD.
- **Integridade do microSD** — queda de energia no meio de uma escrita;
  mitigação é escrita atômica, versão de formato e funcionar sem SD.
- **Dependência de terceiro** — disponibilidade e limites do plano gratuito.

## Documentos

- [ROADMAP.md](ROADMAP.md) — etapas 0–6, prova de sucesso e andamento de cada uma
- [VIDA.md](VIDA.md) — humor, estados comportamentais, personalidade e memória local
- [FACE.md](FACE.md) — face V2: formas dos olhos, overlays, gestos e o que entra agora
- [Plano revisado de face](PLANO-FACE-E-COMPORTAMENTO-2026-11-02.md) — simplificação proposta, contratos, sequência e critérios de aceite; não implementado

Planejados:


- `HARDWARE.md` — pinout detalhado, energia e cabeamento dos servos
- `SAFETY.md` — máquina de estados do `motion_safety` e limiares

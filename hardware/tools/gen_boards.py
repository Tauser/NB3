"""Generate the NB3 base motherboard and rear port board schematics.

Run from anywhere: python hardware/tools/gen_boards.py
Outputs hardware/placa-mae/, hardware/placa-portas/, hardware/placa-cabeca/ and hardware/lib/NB3.kicad_sym.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from kicad_sym import SymbolLibs, KICAD_SYMBOLS  # noqa: E402
from schgen import Schematic, box_symbol, write_symbol_lib  # noqa: E402

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB = os.path.join(HW, "lib", "NB3.kicad_sym")

# ---------------------------------------------------------------- footprints
R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
C0805 = "Capacitor_SMD:C_0805_2012Metric"
C1206 = "Capacitor_SMD:C_1206_3216Metric"
TP = "TestPoint:TestPoint_Pad_D1.5mm"
SOT235 = "Package_TO_SOT_SMD:SOT-23-5"


def ph(n):
    return f"Connector_JST:JST_PH_B{n}B-PH-K_1x{n:02d}_P2.00mm_Vertical"


def xh(n):
    return f"Connector_JST:JST_XH_B{n}B-XH-A_1x{n:02d}_P2.50mm_Vertical"


# ------------------------------------------------------------ custom symbols
def custom_symbols():
    P, I, O, B, N, OC, PO = "passive", "input", "output", "bidirectional", "power_in", "open_collector", "power_out"
    tps61088 = box_symbol(
        "TPS61088", "U",
        left=[("9", "VIN", N), ("2", "EN", I), ("13", "MODE", I), ("10", "SS", P), ("19", "ILIM", P),
              ("1", "VCC", P), None, ("20", "AGND", N), ("21", "PGND", N), ("11", "NC", P), ("12", "NC", P)],
        right=[("4", "SW", P), ("5", "SW", P), ("6", "SW", P), ("7", "SW", P), ("8", "BOOT", P), ("3", "FSW", P),
               ("14", "VOUT", PO), ("15", "VOUT", P), ("16", "VOUT", P), ("17", "FB", I), ("18", "COMP", P)],
        footprint="Package_DFN_QFN:Texas_VQFN-RHL-20",
        description="10 A synchronous boost, VQFN-20 RHL (pinout from TPS61088-Q1 SLVSE52A)", width=15.24)
    max17048 = box_symbol(
        "MAX17048", "U",
        left=[("3", "VDD", N), ("2", "CELL", I), ("1", "CTG", P), ("6", "QSTRT", I), ("4", "GND", N), ("9", "EP", P)],
        right=[("8", "SDA", B), ("7", "SCL", I), ("5", "~{ALRT}", OC)],
        footprint="Package_DFN_QFN:TDFN-8-1EP_2x2mm_P0.5mm_EP0.8x1.2mm",
        description="1-cell ModelGauge fuel gauge, I2C 0x36, TDFN-8 2x2", width=12.7)
    tps3828 = box_symbol(
        "TPS3828-33", "U",
        left=[("5", "VDD", N), ("4", "WDI", I), ("3", "~{MR}", I)],
        right=[("1", "~{RESET}", OC), None, ("2", "GND", N)],
        footprint="Package_TO_SOT_SMD:SOT-23-5",
        description="Supervisor 2.93 V + watchdog 1.6 s (min 0.9 s), open-drain reset; WDI high-Z disables "
                    "the watchdog (pinout from SGLS143)", width=10.16)
    left = ["3V3", "3V3", "RST", "IO4", "IO5", "IO6", "IO7", "IO15", "IO16", "IO17", "IO18", "IO8", "IO3",
            "IO46", "IO9", "IO10", "IO11", "IO12", "IO13", "IO14", "5V0", "GND"]
    right = ["GND", "IO43", "IO44", "IO1", "IO2", "IO42", "IO41", "IO40", "IO39", "IO38", "IO37", "IO36",
             "IO35", "IO0", "IO45", "IO48", "IO47", "IO21", "IO20", "IO19", "GND", "GND"]

    def kind(n):
        return N if n in ("3V3", "GND") else (P if n in ("5V0", "RST") else B)  # RST: RC inside the DevKit

    devkit = box_symbol(
        "ESP32-S3-DEV-KIT", "U",
        left=[(str(i + 1), n, kind(n)) for i, n in enumerate(left)],
        right=[(str(i + 23), n, kind(n)) for i, n in enumerate(right)],
        footprint="NB3:Waveshare_ESP32-S3-DEV-KIT",
        description="Waveshare ESP32-S3-DEV-KIT N32R16V on 2x 1x22 female headers (DevKitC-1 pinout)",
        width=17.78)
    ltr553 = box_symbol(
        "LTR-553ALS-WA", "U",
        left=[("8", "VDD", N), ("5", "LEDA", P), ("3", "LDR", P), ("4", "LEDK", P), ("6", "GND", N)],
        right=[("1", "SDA", B), ("7", "SCL", I), ("2", "~{INT}", OC)],
        footprint="NB3:LiteOn_LTR-553ALS-WA",
        description="Ambient light + proximity sensor, I2C 0x23, VDD 2.4-3.6 V, LED 2.5-4.35 V (pinout from the "
                    "LTR-553ALS datasheet; footprint still to be drawn)", width=10.16)
    return [tps61088, max17048, tps3828, devkit, ltr553]


def libs():
    return SymbolLibs(extra={"NB3": LIB})


# ---------------------------------------------------------------- motherboard
def motherboard():
    s = Schematic("placa-mae", "NoiseBot v3 - placa da base (energia e servos)", "0.3",
                  comments=["Sem ESP: o cerebro fica na placa da cabeca, ligado pelo cabo do pescoco (J15). "
                            "CH32V003 cuida de LEDs, botoes e sinais lentos, como o PY32 da base do StackChan",
                            "Energia no modelo do corpo do StackChan + carregador e 3V3 proprios",
                            "Gerado por hardware/tools/gen_boards.py - editar o script, nao este arquivo"],
                  libs=libs(), paper="A1", width=800)
    R = lambda ref, val, a, b, fp=R0603, **k: s.add("Device:R", ref, val, {1: a, 2: b}, fp, **k)
    C = lambda ref, val, a, b, fp=C0603, **k: s.add("Device:C", ref, val, {1: a, 2: b}, fp, **k)
    T = lambda ref, net: s.add("Connector:TestPoint", ref, net, {1: net}, TP)
    FLAG = lambda ref, net: s.add("power:PWR_FLAG", ref, "PWR_FLAG", {1: net}, "")

    s.block("1. Entrada USB (vem da placa de portas)",
            "PTC 3 A + TVS. O USB-C e os resistores CC de 5,1 k ficam na placa de portas.")
    s.add("Connector_Generic:Conn_01x04", "J1", "Placa de portas", {
        1: "VBUS_IN", 2: "VBUS_IN", 3: "GND", 4: "GND"}, xh(4))
    s.add("Device:Polyfuse", "F1", "PTC 3A hold 1812", {1: "VBUS_IN", 2: "VBUS"}, "Fuse:Fuse_1812_4532Metric")
    s.add("Device:D_TVS", "D1", "SMBJ6.0CA", {1: "VBUS", 2: "GND"}, "Diode_SMD:D_SMB")
    C("C1", "10u 10V", "VBUS", "GND", C0805)
    T("TP1", "VBUS")
    FLAG("#FLG1", "VBUS")
    FLAG("#FLG2", "GND")
    T("TP10", "GND")

    s.block("2. Carregador com power-path (no lugar do AXP2101 do CoreS3)",
            "BQ24074: entrada limitada a 1,46 A (R ILIM 1,1 k), carga 0,89 A (R ISET 1 k), SYS regulado em 4,4 V com USB "
            "e = bateria sem USB. TMR e ITERM abertos = timers e terminacao padrao. Sem NTC: 10 k fixo no TS.")
    s.add("Battery_Management:BQ24074RGT", "U1", "BQ24074RGT", {
        1: "TS", 2: "BAT", 3: "BAT", 4: "GND", 5: "SYS", 6: "GND", 7: "CHG_PG_N", 8: "GND",
        9: "CHG_STAT_N", 10: "SYS", 11: "SYS", 12: "ILIM", 13: "VBUS", 14: None, 15: None, 16: "ISET", 17: "GND"})
    R("R1", "10k", "TS", "GND")
    R("R2", "1.1k 1%", "ILIM", "GND")
    R("R3", "1k 1%", "ISET", "GND")
    C("C2", "1u 16V", "VBUS", "GND")
    C("C3", "4.7u 10V", "SYS", "GND", C0805)
    C("C4", "22u 10V", "SYS", "GND", C0805)
    C("C5", "4.7u 10V", "BAT", "GND", C0805)
    T("TP2", "SYS")

    s.block("3. Bateria e medidor",
            "Bateria 1S 3000 mAh (73 x 55 x 5 mm) com placa de protecao propria. MAX17048 em 0x36.")
    s.add("Connector_Generic:Conn_01x02", "J2", "Bateria 1S", {1: "BAT", 2: "GND"}, xh(2))
    s.add("NB3:MAX17048", "U2", "MAX17048G+T10", {
        1: "GND", 2: "BAT", 3: "BAT", 4: "GND", 5: "FG_ALRT_N", 6: "GND", 7: "SCL", 8: "SDA", 9: "GND"})
    C("C6", "1u 10V", "BAT", "GND")
    T("TP3", "BAT")

    s.block("4. 3,3 V da logica da base",
            "TPS63001 buck-boost fixo em 3,3 V a partir do SYS (3,0-4,4 V), so para a logica da base: CH32V003, "
            "INA226, trava, watchdog, toque, medidor e sensores VL53. A cabeca tem o proprio 3,3 V. PS/SYNC em GND = "
            "power-save.")
    s.add("Regulator_Switching:TPS63001", "U3", "TPS63001", {
        1: "+3V3", 2: "BB_L2", 3: "GND", 4: "BB_L1", 5: "SYS", 6: "SYS", 7: "GND", 8: "VINA", 9: "GND",
        10: "+3V3", 11: "GND"}, "Package_SON:Texas_DRC0010J")
    s.add("Device:L", "L1", "2.2u 1.5A", {1: "BB_L1", 2: "BB_L2"}, "Inductor_SMD:L_Taiyo-Yuden_NR-30xx")
    R("R4", "100", "SYS", "VINA")
    C("C7", "100n", "VINA", "GND")
    C("C8", "10u 10V", "SYS", "GND", C0805)
    C("C9", "10u 10V", "+3V3", "GND", C0805)
    C("C10", "10u 10V", "+3V3", "GND", C0805)
    FLAG("#FLG3", "VINA")
    T("TP4", "+3V3")

    s.block("5. Boost dos servos (bateria -> 5,22 V)",
            "TPS61088 como no corpo do StackChan. VOUT = 1,204 x (1 + 110k/33k) = 5,22 V. MODE aberto = PFM: "
            "ILIM = 1.190.000 / R = 4,4 A de pico com 270k (minimo ~3,1 A). Mantem o pico da bateria abaixo da "
            "protecao dela; conferir contra o stall dos dois SCS0009. FSW 330k entre FSW e SW. "
            "Compensacao 15k + 10n // 100p: conferir no WEBENCH.")
    s.add("NB3:TPS61088", "U4", "TPS61088RHLR", {
        9: "BAT", 2: "BOOST_EN", 13: None, 10: "BOOST_SS", 19: "BOOST_ILIM", 1: "BOOST_VCC", 20: "GND",
        21: "GND", 11: "GND", 12: "GND", 4: "BOOST_SW", 5: "BOOST_SW", 6: "BOOST_SW", 7: "BOOST_SW",
        8: "BOOST_BOOT", 3: "BOOST_FSW", 14: "BOOST_OUT", 15: "BOOST_OUT", 16: "BOOST_OUT", 17: "BOOST_FB",
        18: "BOOST_COMP"})
    s.add("Device:L", "L2", "2.2u 12A sat", {1: "BAT", 2: "BOOST_SW"}, "Inductor_SMD:L_7.3x7.3_H4.5")
    R("R5", "10k", "+3V3", "BOOST_EN")
    R("R6", "330k", "BOOST_FSW", "BOOST_SW")
    C("C11", "100n", "BOOST_BOOT", "BOOST_SW")
    C("C12", "2.2u 10V", "BOOST_VCC", "GND")
    C("C13", "47n", "BOOST_SS", "GND")
    R("R7", "270k 1%", "BOOST_ILIM", "GND")
    R("R8", "110k 1%", "BOOST_OUT", "BOOST_FB")
    R("R9", "33k 1%", "BOOST_FB", "GND")
    R("R10", "15k", "BOOST_COMP", "BOOST_RC")
    C("C14", "10n", "BOOST_RC", "GND")
    C("C15", "100p", "BOOST_COMP", "GND")
    C("C16", "22u 10V", "BAT", "GND", C1206)
    C("C17", "22u 10V", "BAT", "GND", C1206)
    C("C18", "100n", "BAT", "GND")
    C("C19", "22u 10V", "BOOST_OUT", "GND", C1206)
    C("C20", "22u 10V", "BOOST_OUT", "GND", C1206)
    C("C21", "22u 10V", "BOOST_OUT", "GND", C1206)
    T("TP5", "BOOST_OUT")

    s.block("6. Chave e corrente dos servos (VM_EN, INA226)",
            "JP1 1-2 = boost (com bateria); 2-3 = USB direto (agora, sem bateria). Q1 (12 A, 9,5 mOhm) so liga com "
            "VM_EN alto; R12 mantem desligado com o CH32V003 recem-ligado (GPIOs como entrada). motion_safety "
            "(no ESP) pede VM_EN ao CH32V003 por I2C (PC0, via R31) e le a corrente no INA226 (0x40, shunt "
            "10 mOhm, fundo de escala 8,2 A). Trava de falha em hardware (U13): Q alto forca VM_EN baixo por Q4, "
            "e Q ganha mesmo com PRE e CLR juntos. Arma com ALERT do INA226, com EN do ESP baixo (liga, botao, "
            "supervisor, cabeca desligada) e no boot; so solta com pulso em FAULT_CLR_N (PC3), o reset explicito. "
            "Estado lido no PC4. Watchdog externo U14: sem bordas no WDI (PC5) por ~1,6 s ele derruba o EN do ESP "
            "e arma a trava; cobre panico e reset por software, que nao mexem no EN. O CH32V003 so gera borda "
            "quando o ESP manda alimentar, entao o watchdog prova que o ESP esta vivo. WDI em alta impedancia "
            "(CH32V003 iniciando) desliga o watchdog. F2 e reserva lenta contra curto (o boost nao limita curto "
            "na saida); dimensionar com os dois servos andando.")
    s.add("Jumper:SolderJumper_3_Open", "JP1", "Fonte VM", {1: "BOOST_OUT", 2: "VM_SRC", 3: "VBUS"},
          "Jumper:SolderJumper-3_P1.3mm_Open_RoundedPad1.0x1.5mm_NumberLabels")
    s.add("Transistor_FET:DMP3013SFV", "Q1", "DMP3013SFV", {1: "VM_SRC", 2: "VM_SRC", 3: "VM_SRC", 4: "VM_GATE",
                                                        5: "VM_SW"})
    R("R29", "10m 1% 1206", "VM_SW", "VM_SENSE", "Resistor_SMD:R_1206_3216Metric")
    s.add("Device:Polyfuse", "F2", "PTC 2A hold 1812", {1: "VM_SENSE", 2: "VM"}, "Fuse:Fuse_1812_4532Metric")
    s.add("Sensor_Energy:INA226", "U12", "INA226AIDGSR", {
        10: "VM_SW", 9: "VM_SENSE", 8: "VM", 6: "+3V3", 7: "GND", 1: "GND", 2: "GND", 4: "SDA", 5: "SCL",
        3: "FAULT_SET_N"})
    C("C35", "100n", "+3V3", "GND")
    R("R30", "10k", "+3V3", "FAULT_SET_N")
    R("R31", "2.2k", "VM_EN_MCU", "VM_EN")
    s.add("74xGxx:74AUC1G74", "U13", "SN74LVC1G74DCTR", {
        1: "GND", 2: "GND", 3: None, 4: "GND", 5: "FAULT", 6: "FAULT_CLR_N", 7: "FAULT_SET_N", 8: "+3V3"},
        "Package_SO:SSOP-8_2.95x2.8mm_P0.65mm")
    C("C36", "100n", "+3V3", "GND")
    R("R32", "10k", "+3V3", "FAULT_CLR_N")
    s.add("Device:D_Schottky", "D2", "BAT54WS", {1: "ESP_EN", 2: "FAULT_SET_N"}, "Diode_SMD:D_SOD-323")
    s.add("Transistor_FET:2N7002", "Q4", "2N7002", {1: "FAULT", 2: "GND", 3: "VM_EN"})
    s.add("NB3:TPS3828-33", "U14", "TPS3828-33DBVR", {5: "+3V3", 4: "WDT_KICK", 3: None, 1: "ESP_EN", 2: "GND"},
          SOT235)
    C("C37", "100n", "+3V3", "GND")
    R("R11", "10k", "VM_SRC", "VM_GATE")
    s.add("Transistor_FET:2N7002", "Q2", "2N7002", {1: "VM_EN", 2: "GND", 3: "VM_GATE"})
    R("R12", "100k", "VM_EN", "GND")
    s.add("Device:C_Polarized", "C22", "470u 10V", {1: "VM", 2: "GND"}, "Capacitor_SMD:CP_Elec_8x10")
    C("C23", "22u 10V", "VM", "GND", C1206)
    C("C24", "100n", "VM", "GND")
    T("TP6", "VM")

    s.block("7. Barramento dos servos (meio-duplex, substitui o FE-TTLinker)",
            "Circuito do corpo do StackChan: TX baixo liga o 126 e desliga o 125; com TX alto o barramento fica no "
            "pull-up de 3,3 V. Conectores no padrao dos SCS0009 (sinal, VM, GND).")
    s.add("Transistor_BJT:MMBT3906", "Q3", "MMBT3906", {1: "TX_B", 2: "+3V3", 3: "TX_EN"})
    R("R13", "1k", "SERVO_TX", "TX_B")
    R("R14", "10k", "TX_EN", "GND")
    s.add("74xGxx:74LVC1G126", "U5", "74LVC1G126", {1: "TX_EN", 2: "SERVO_TX", 3: "GND", 4: "SERVO_SIG", 5: "+3V3"},
          SOT235)
    s.add("74xGxx:74LVC1G125", "U6", "74LVC1G125", {1: "TX_EN", 2: "SERVO_SIG", 3: "GND", 4: "SERVO_RX", 5: "+3V3"},
          SOT235)
    R("R15", "10k", "+3V3", "SERVO_SIG")
    R("R16", "10k", "+3V3", "SERVO_RX")
    R("R17", "10k", "+3V3", "SERVO_TX")
    C("C25", "100n", "+3V3", "GND")
    C("C26", "100n", "+3V3", "GND")
    s.add("Connector_Generic:Conn_01x03", "J3", "Servo pan", {1: "SERVO_SIG", 2: "VM", 3: "GND"},
          "Connector_Molex:Molex_SPOX_5267-03A_1x03_P2.50mm_Vertical")
    s.add("Connector_Generic:Conn_01x03", "J4", "Servo tilt", {1: "SERVO_SIG", 2: "VM", 3: "GND"},
          "Connector_Molex:Molex_SPOX_5267-03A_1x03_P2.50mm_Vertical")
    T("TP11", "SERVO_SIG")

    s.block("8. Cabo do pescoco (para a placa da cabeca)",
            "Espelho do J1 da cabeca. SYS sobe para o 3,3 V da cabeca; ESP_EN desce para o CH32V003, a trava, "
            "o watchdog e o toque. Pull-ups do I2C ficam na cabeca. LEDs e botoes ficam no CH32V003, entao so "
            "sinais de audio, servo e I2C cruzam o pescoco.")
    s.add("Connector_Generic:Conn_01x15", "J15", "Pescoco", {
        1: "SYS", 2: "SYS", 3: "GND", 4: "GND", 5: "GND", 6: "SDA", 7: "SCL", 8: "SERVO_TX", 9: "SERVO_RX",
        10: "I2S_BCLK", 11: "I2S_WS", 12: "AMP_DIN", 13: "SYS", 14: "GND", 15: "ESP_EN"},
        "Connector_JST:JST_GH_BM15B-GHS-TBT_1x15-1MP_P1.25mm_Vertical")
    T("TP12", "ESP_EN")

    s.block("9. Microcontrolador da base CH32V003 (I2C escravo 0x24)",
            "Faz o papel do PY32 da base do StackChan: registradores por I2C para o ESP. LEDs WS2812 pelo SPI "
            "(PC6) com DMA; botoes, carregador e alerta do medidor como entradas; VM_EN, FAULT_CLR_N, WDT_KICK e "
            "SD do amplificador como saidas. PD7 em modo GPIO (option byte): le o EN do ESP para derrubar VM_EN "
            "e, em dreno aberto, segura a cabeca em reset quando o robo esta desligado (botao liga de novo). "
            "VL53: frente sem XSHUT; esquerda e direita em reset enquanto a frente troca de endereco. "
            "Gravacao pelo SWIO (J5, WCH-LinkE).")
    s.add("MCU_WCH_RiscV:CH32V003FxPx", "U8", "CH32V003F4P6", {
        1: "CHG_STAT_N", 2: "CHG_PG_N", 3: "BTN_PWR", 4: "ESP_EN", 5: "XSHUT_L", 6: "XSHUT_R", 7: "GND",
        8: "BTN_VOLDN", 9: "+3V3", 10: "VM_EN_MCU", 11: "SDA", 12: "SCL", 13: "FAULT_CLR_N", 14: "FAULT",
        15: "WDT_KICK", 16: "LED_DATA", 17: "AMP_SD", 18: "SWIO", 19: "BTN_VOLUP", 20: "FG_ALRT_N"})
    C("C27", "100n", "+3V3", "GND")
    C("C30", "1u 10V", "+3V3", "GND")
    s.add("Connector_Generic:Conn_01x03", "J5", "SWIO", {1: "+3V3", 2: "SWIO", 3: "GND"},
          "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical")
    T("TP8", "SDA")
    T("TP9", "SCL")

    s.block("10. Toque do corpo AT42QT1070 (0x1B, 3 areas)",
            "Modo I2C (MODE em GND), lido pelo ESP. RESET no EN do ESP. CHANGE so no ponto de teste, com o pull-up "
            "de 47 k pedido pelo datasheet. Rs de 4,7 k perto do CI: conferir no datasheet e ajustar ao tamanho "
            "das placas de toque. KEY3/KEY4 livres.")
    s.add("Sensor_Touch:AT42QT1070-S", "U9", "AT42QT1070-SSU", {
        1: "+3V3", 2: "GND", 3: "SDA", 4: "ESP_EN", 5: "TOUCH_CHG_N", 6: "SCL", 7: None, 8: None, 9: None,
        10: None, 11: "TOUCH_K2", 12: "TOUCH_K1", 13: "TOUCH_K0", 14: "GND"})
    C("C28", "100n", "+3V3", "GND")
    R("R18", "47k", "+3V3", "TOUCH_CHG_N")
    R("R33", "4.7k", "TOUCH_K0", "TOUCH_PAD0")
    R("R34", "4.7k", "TOUCH_K1", "TOUCH_PAD1")
    R("R35", "4.7k", "TOUCH_K2", "TOUCH_PAD2")
    T("TP7", "TOUCH_CHG_N")

    s.block("11. Amplificador MAX98357A",
            "Alimentado pelo SYS. SD_MODE pelo CH32V003 (PC7): desligado no boot (pull-down interno), alto = canal "
            "esquerdo. GAIN_SLOT aberto = 9 dB, como o modulo de hoje.")
    s.add("Audio:MAX98357A", "U10", "MAX98357AETE+T", {
        1: "AMP_DIN", 2: None, 3: "GND", 4: "AMP_SD", 7: "SYS", 8: "SYS", 9: "SPK_P", 10: "SPK_N",
        11: "GND", 14: "I2S_WS", 15: "GND", 16: "I2S_BCLK", 17: "GND"})
    C("C32", "10u 10V", "SYS", "GND", C0805)
    C("C33", "100n", "SYS", "GND")
    s.add("Connector_Generic:Conn_01x02", "J7", "Alto-falante", {1: "SPK_P", 2: "SPK_N"}, ph(2))

    s.block("12. LEDs WS2812 (conversor de nivel)",
            "Dados do CH32V003 (PC6). SN74LV1T125 (mesma pinagem do 74AHCT1G125) leva o sinal de 3,3 V para o "
            "nivel do SYS.")
    s.add("74xGxx:74AHCT1G125", "U11", "SN74LV1T125DBV", {1: "GND", 2: "LED_DATA", 3: "GND", 4: "LED_Y", 5: "SYS"},
          SOT235)
    R("R26", "33", "LED_Y", "LED_DIN")
    C("C34", "100n", "SYS", "GND")
    s.add("Connector_Generic:Conn_01x03", "J8", "LEDs WS2812", {1: "SYS", 2: "LED_DIN", 3: "GND"}, ph(3))

    s.block("13. Conectores da carcaca",
            "Botoes no CH32V003 (liga/desliga no PD6, volume no PD0 e PD2). Tres placas de toque no J11. VL53 em "
            "0x29 de fabrica; enderecos novos 0x2A/0x2B (0x30 e da camera).")
    s.add("Connector_Generic:Conn_01x04", "J10", "Botoes", {1: "BTN_PWR", 2: "BTN_VOLDN", 3: "BTN_VOLUP", 4: "GND"},
          ph(4))
    s.add("Connector_Generic:Conn_01x04", "J11", "Toque", {1: "TOUCH_PAD0", 2: "TOUCH_PAD1", 3: "TOUCH_PAD2",
                                                           4: "GND"}, ph(4))
    for ref, name, xs in (("J12", "VL53 frente", None), ("J13", "VL53 esquerda", "XSHUT_L"),
                          ("J14", "VL53 direita", "XSHUT_R")):
        s.add("Connector_Generic:Conn_01x05", ref, name, {1: "+3V3", 2: "GND", 3: "SDA", 4: "SCL", 5: xs}, ph(5))
    return s


# ---------------------------------------------------------------- head board
def headboard():
    s = Schematic("placa-cabeca", "NoiseBot v3 - placa da cabeca (cerebro)", "0.2",
                  comments=["ESP32-S3-WROOM-1 N16R8, camera OV2640 e tela em fita, portas A/B/C, cabo do pescoco",
                            "Referencia de circuito: CoreS3 (camera, expansor, sensores, microSD no SPI da tela)",
                            "Gerado por hardware/tools/gen_boards.py - editar o script, nao este arquivo"],
                  libs=libs(), paper="A1", width=800)
    R = lambda ref, val, a, b, fp=R0603, **k: s.add("Device:R", ref, val, {1: a, 2: b}, fp, **k)
    C = lambda ref, val, a, b, fp=C0603, **k: s.add("Device:C", ref, val, {1: a, 2: b}, fp, **k)
    T = lambda ref, net: s.add("Connector:TestPoint", ref, net, {1: net}, TP)
    FLAG = lambda ref, net: s.add("power:PWR_FLAG", ref, "PWR_FLAG", {1: net}, "")
    SCHOTTKY = lambda ref, k, a: s.add("Device:D_Schottky", ref, "B5819W", {1: k, 2: a}, "Diode_SMD:D_SOD-123")

    s.block("1. Cabo do pescoco (para a placa da base)",
            "So sinais lentos. VSYS e a saida SYS do BQ24074 na base (3,0-4,4 V), em tres vias. ESP_EN vai ao "
            "CH32V003, a trava, o watchdog e o toque da base; o watchdog e o CH32V003 tambem podem derrubar o EN. "
            "Pull-ups do I2C ficam aqui, na cabeca.")
    s.add("Connector_Generic:Conn_01x15", "J1", "Pescoco", {
        1: "VSYS", 2: "VSYS", 3: "GND", 4: "GND", 5: "GND", 6: "SDA", 7: "SCL", 8: "SERVO_TX", 9: "SERVO_RX",
        10: "I2S_BCLK", 11: "I2S_WS", 12: "AMP_DIN", 13: "VSYS", 14: "GND", 15: "ESP_EN"},
        "Connector_JST:JST_GH_BM15B-GHS-TBT_1x15-1MP_P1.25mm_Vertical")
    R("R1", "4.7k", "+3V3", "SDA")
    R("R2", "4.7k", "+3V3", "SCL")
    FLAG("#FLG1", "VSYS")
    FLAG("#FLG2", "GND")
    T("TP1", "VSYS")
    T("TP2", "GND")

    s.block("2. USB-C de gravacao e alimentacao da cabeca",
            "USB nativo do S3 (USB-Serial-JTAG): grava e da log sem conversor. VBUS e VSYS entram por Schottky no "
            "TPS63001, entao a cabeca liga pelo USB mesmo com a base desligada. Rd de 5,1 k em CC1 e CC2.")
    s.add("Connector:USB_C_Receptacle_USB2.0_16P", "J2", "USB-C", {
        "A1": "GND", "A4": "VBUS", "A5": "CC1", "A6": "USB_DP", "A7": "USB_DN", "A8": None, "A9": "VBUS",
        "B1": "GND", "B4": "VBUS", "B5": "CC2", "B6": "USB_DP", "B7": "USB_DN", "B8": None, "B9": "VBUS",
        "S1": "GND", "A12": "GND", "B12": "GND"}, "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12")
    R("R3", "5.1k 1%", "CC1", "GND")
    R("R4", "5.1k 1%", "CC2", "GND")
    s.add("Power_Protection:USBLC6-2SC6", "U1", "USBLC6-2SC6", {
        1: "USB_DP", 2: "GND", 3: "USB_DN", 4: "USB_DN", 5: "VBUS", 6: "USB_DP"}, "Package_TO_SOT_SMD:SOT-23-6")
    SCHOTTKY("D1", "VIN_HEAD", "VBUS")
    SCHOTTKY("D2", "VIN_HEAD", "VSYS")
    C("C1", "10u 10V", "VBUS", "GND", C0805)
    FLAG("#FLG3", "VBUS")

    s.block("3. 3,3 V da cabeca",
            "TPS63001 buck-boost fixo em 3,3 V (1,8-5,5 V na entrada), igual ao da base: ESP, tela, camera, "
            "sensores e microSD. Os picos dos servos ficam na base, longe deste trilho. As portas tem 5 V proprio.")
    s.add("Regulator_Switching:TPS63001", "U2", "TPS63001", {
        1: "+3V3", 2: "BB_L2", 3: "GND", 4: "BB_L1", 5: "VIN_HEAD", 6: "VIN_HEAD", 7: "GND", 8: "VINA",
        9: "GND", 10: "+3V3", 11: "GND"}, "Package_SON:Texas_DRC0010J")
    s.add("Device:L", "L1", "2.2u 1.5A", {1: "BB_L1", 2: "BB_L2"}, "Inductor_SMD:L_Taiyo-Yuden_NR-30xx")
    R("R5", "100", "VIN_HEAD", "VINA")
    C("C2", "100n", "VINA", "GND")
    C("C3", "10u 10V", "VIN_HEAD", "GND", C0805)
    C("C4", "22u 10V", "+3V3", "GND", C0805)
    C("C5", "22u 10V", "+3V3", "GND", C0805)
    FLAG("#FLG4", "VINA")
    FLAG("#FLG5", "VIN_HEAD")
    T("TP3", "+3V3")

    s.block("4. ESP32-S3-WROOM-1-N16R8",
            "Flash e PSRAM em 3,3 V: GPIO47/48 sao 3,3 V neste modulo; 35-37 ficam com a PSRAM octal. Straps: 45 "
            "(tensao da flash) so no DC da tela, sem pull-up; 0 so no BOOT; 46 no TX da porta C (saida do ESP, o "
            "modulo externo nao puxa); 3 na porta B (so pesa com eFuse de JTAG gravado). Porta B no IO3/IO9 "
            "(ADC1), porta C no IO7 (RX) e IO46 (TX). Log pelo USB, nao pela UART0.")
    s.add("RF_Module:ESP32-S3-WROOM-1", "U3", "ESP32-S3-WROOM-1-N16R8", {
        1: "GND", 2: "+3V3", 3: "ESP_EN", 4: "SDA", 5: "SCL", 6: "CAM_VSYNC", 7: "PORTC_RX", 8: "CAM_Y9",
        9: "CAM_PCLK", 10: "SERVO_TX", 11: "SERVO_RX", 12: "CAM_HREF", 13: "USB_DN", 14: "USB_DP",
        15: "PORTB_IO1", 16: "PORTC_TX", 17: "PORTB_IO2", 18: "LCD_CS", 19: "SPI_MOSI", 20: "SPI_SCLK",
        21: "SPI_MISO", 22: "CAM_Y8", 23: "LCD_BL", 24: "CAM_Y6", 25: "CAM_Y7", 26: "LCD_DC", 27: "BOOT",
        28: None, 29: None, 30: None, 31: "CAM_Y5", 32: "MIC_DOUT", 33: "I2S_BCLK", 34: "I2S_WS",
        35: "AMP_DIN", 36: "CAM_Y4", 37: "SD_CS", 38: "CAM_Y3", 39: "CAM_Y2", 40: "GND", 41: "GND"})
    C("C6", "22u 10V", "+3V3", "GND", C0805)
    C("C7", "100n", "+3V3", "GND")
    R("R6", "10k", "+3V3", "ESP_EN")
    C("C8", "1u 10V", "ESP_EN", "GND")
    s.add("Switch:SW_Push", "SW1", "RESET", {1: "ESP_EN", 2: "GND"}, "Button_Switch_SMD:SW_SPST_TL3342")
    R("R7", "10k", "+3V3", "BOOT")
    s.add("Switch:SW_Push", "SW2", "BOOT", {1: "BOOT", 2: "GND"}, "Button_Switch_SMD:SW_SPST_TL3342")
    T("TP4", "ESP_EN")
    T("TP5", "BOOT")

    s.block("5. Expansor AW9523B (0x58)",
            "O que nao precisa de GPIO: resets e power-down de tela, toque e camera, clock da camera e 5 V das "
            "portas na P1 (push-pull); interrupcoes do toque, luz, RTC e IMU na P0 como entradas, lidas por "
            "polling (INT do expansor sem GPIO livre). RST no EN: reseta junto com o ESP. Pull-downs deixam clock "
            "da camera e 5 V das portas desligados ate o firmware configurar.")
    s.add("Interface_Expansion:AW9523B", "U4", "AW9523B", {
        1: "LCD_RST", 2: "TP_RST", 3: "CAM_PWDN", 4: "CAM_RESET", 5: "TP_INT", 6: "ALS_INT", 7: "RTC_INT_N",
        8: "IMU_INT1", 9: "GND", 10: None, 11: None, 12: None, 13: None, 14: "CAM_XCLK_EN", 15: "PORT_PWR_EN",
        16: None, 17: None, 18: "GND", 19: "SCL", 20: "SDA", 21: "+3V3", 22: None, 23: "ESP_EN", 24: "GND",
        25: "GND"})
    C("C9", "100n", "+3V3", "GND")
    R("R8", "10k", "+3V3", "CAM_RESET")
    R("R9", "10k", "+3V3", "CAM_PWDN")
    R("R17", "100k", "CAM_XCLK_EN", "GND")
    R("R18", "100k", "PORT_PWR_EN", "GND")

    s.block("6. Camera OV2640 (fita de 24 vias, 0,5 mm)",
            "Pinagem do conector conferida em duas fontes (SunFounder ESP32 extension e CoreS3). DOVDD 3,3 V, "
            "AVDD 2,8 V e DVDD 1,2 V por LDOs proprios. XCLK de 20 MHz por oscilador (libera um GPIO; "
            "esp32-camera com pin_xclk = -1), ligado pelo AW9523B. Y0/Y1 nao usados (8 bits). Conferir o lado dos "
            "contatos do FH12 contra a fita da camera comprada.")
    s.add("Connector_Generic:Conn_01x24", "J3", "Camera OV2640", {
        1: None, 2: None, 3: "CAM_Y4", 4: "CAM_Y3", 5: "CAM_Y5", 6: "CAM_Y2", 7: "CAM_Y6", 8: "CAM_PCLK",
        9: "CAM_Y7", 10: "GND", 11: "CAM_Y8", 12: "CAM_XCLK", 13: "CAM_Y9", 14: "+3V3", 15: "CAM_DVDD",
        16: "CAM_HREF", 17: "CAM_PWDN", 18: "CAM_VSYNC", 19: "CAM_RESET", 20: "SCL", 21: "CAM_AVDD",
        22: "SDA", 23: "GND", 24: None}, "Connector_FFC-FPC:Hirose_FH12-24S-0.5SH_1x24-1MP_P0.50mm_Horizontal")
    s.add("Regulator_Linear:ME6211C28M5", "U5", "ME6211C28M5G", {1: "+3V3", 2: "GND", 3: "+3V3", 4: None,
                                                                5: "CAM_AVDD"})
    s.add("Regulator_Linear:ME6211C12M5", "U6", "ME6211C12M5G", {1: "+3V3", 2: "GND", 3: "+3V3", 4: None,
                                                                5: "CAM_DVDD"})
    C("C10", "1u 10V", "+3V3", "GND")
    C("C11", "1u 10V", "CAM_AVDD", "GND")
    C("C12", "1u 10V", "CAM_DVDD", "GND")
    C("C13", "100n", "+3V3", "GND")
    C("C14", "100n", "CAM_AVDD", "GND")
    C("C15", "100n", "CAM_DVDD", "GND")
    s.add("Oscillator:ASE-xxxMHz", "X1", "ASE-20.000MHZ", {1: "CAM_XCLK_EN", 2: "GND", 3: "XCLK_OSC", 4: "+3V3"},
          "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm")
    R("R19", "22", "XCLK_OSC", "CAM_XCLK")
    C("C19", "100n", "+3V3", "GND")

    s.block("7. Tela e toque (conector provisorio)",
            "Tela em fita ainda nao escolhida (2,0\" 320x240 com toque, como a do StackChan): este conector so fixa "
            "os sinais. Backlight por Q1 no lado do catodo (PWM no GPIO21, desligado no boot por R11), para o "
            "brilho automatico pelo LTR-553; conferir corrente e resistor do anodo na tela escolhida. Toque em I2C, "
            "INT e RST pelo AW9523B.")
    s.add("Connector_Generic:Conn_01x12", "J4", "Tela (provisorio)", {
        1: "+3V3", 2: "GND", 3: "SPI_SCLK", 4: "SPI_MOSI", 5: "LCD_CS", 6: "LCD_DC", 7: "LCD_RST",
        8: "LCD_BL_K", 9: "SDA", 10: "SCL", 11: "TP_INT", 12: "TP_RST"},
        "Connector_PinHeader_1.27mm:PinHeader_1x12_P1.27mm_Vertical")
    s.add("Transistor_FET:2N7002", "Q1", "2N7002", {1: "LCD_BL", 2: "GND", 3: "LCD_BL_K"})
    R("R10", "10k", "+3V3", "LCD_CS")
    R("R11", "100k", "LCD_BL", "GND")
    R("R12", "10k", "+3V3", "TP_INT")
    C("C16", "10u 10V", "+3V3", "GND", C0805)

    s.block("8. microSD (SPI junto com a tela)",
            "Mesmo SCLK/MOSI da tela, MISO no GPIO13 e CS no GPIO43 (TXD0: o log da ROM so mexe no CS, com o clock "
            "parado). Pull-ups de 10 k no CS, MISO e nas linhas sem uso.")
    s.add("Connector:Micro_SD_Card", "J5", "microSD", {
        1: "SD_D2", 2: "SD_CS", 3: "SPI_MOSI", 4: "+3V3", 5: "SPI_SCLK", 6: "GND", 7: "SPI_MISO", 8: "SD_D1",
        9: "GND"}, "Connector_Card:microSD_HC_Molex_104031-0811")
    R("R13", "10k", "+3V3", "SD_CS")
    R("R14", "10k", "+3V3", "SPI_MISO")
    R("R15", "10k", "+3V3", "SD_D1")
    R("R16", "10k", "+3V3", "SD_D2")
    C("C17", "10u 10V", "+3V3", "GND", C0805)
    C("C18", "100n", "+3V3", "GND")

    s.block("9. Dois microfones ICS-43434 (modulos)",
            "Par estereo no mesmo DOUT, como o ES7210 duplo do CoreS3: J6 com L/R do modulo em GND (esquerdo), J7 "
            "em 3V3 (direito). Habilita cancelamento de eco e direcao da voz. Modulos em conector para os furos "
            "ficarem onde a carcaca pedir. BCLK e WS sao os mesmos do amplificador na base.")
    s.add("Connector_Generic:Conn_01x05", "J6", "Microfone esquerdo", {
        1: "+3V3", 2: "GND", 3: "I2S_BCLK", 4: "I2S_WS", 5: "MIC_DOUT"}, ph(5))
    s.add("Connector_Generic:Conn_01x05", "J7", "Microfone direito", {
        1: "+3V3", 2: "GND", 3: "I2S_BCLK", 4: "I2S_WS", 5: "MIC_DOUT"}, ph(5))

    s.block("10. Sensores da cabeca (IMU 9 eixos, luz e proximidade, RTC)",
            "Como no CoreS3. BMI270 0x68 (simbolo do BMI160, mesma pinagem) e BMM150 0x10 direto no I2C (PS em 3V3 "
            "= I2C, CSB e SDO em GND): orientacao da cabeca e queda/levantar por aceleracao. LTR-553ALS-WA 0x23 "
            "atras de uma janela na frente: brilho automatico e presenca; LED IR do anodo no 3V3 e LEDK no driver "
            "interno (LDR). PCF8563T 0x51 no lugar do BM8563 (mesma pinagem e registradores), cristal de "
            "32,768 kHz; mantem a hora enquanto houver bateria.")
    s.add("Sensor_Motion:BMI160", "U7", "BMI270", {
        1: "GND", 2: None, 3: None, 4: "IMU_INT1", 5: "+3V3", 6: "GND", 7: "GND", 8: "+3V3", 9: None,
        10: None, 11: None, 12: "+3V3", 13: "SCL", 14: "SDA"})
    C("C20", "100n", "+3V3", "GND")
    s.add("Sensor_Magnetic:BMM150", "U8", "BMM150", {
        "A1": "+3V3", "A3": "SCL", "A5": "GND", "B2": "+3V3", "B4": "SDA", "C1": "GND", "C5": "GND",
        "D2": None, "D4": None, "E1": "GND", "E3": "GND", "E5": "+3V3"})
    C("C21", "100n", "+3V3", "GND")
    s.add("NB3:LTR-553ALS-WA", "U9", "LTR-553ALS-WA", {
        8: "+3V3", 5: "+3V3", 3: "ALS_LDR", 4: "ALS_LDR", 6: "GND", 1: "SDA", 7: "SCL", 2: "ALS_INT"})
    C("C22", "1u 10V", "+3V3", "GND")
    C("C23", "100n", "+3V3", "GND")
    R("R20", "10k", "+3V3", "ALS_INT")
    s.add("Timer_RTC:PCF8563T", "U10", "PCF8563T", {
        1: "RTC_OSCI", 2: "RTC_OSCO", 3: "RTC_INT_N", 4: "GND", 5: "SDA", 6: "SCL", 7: None, 8: "+3V3"})
    s.add("Device:Crystal", "Y1", "32.768k 12.5pF", {1: "RTC_OSCI", 2: "RTC_OSCO"},
          "Crystal:Crystal_SMD_3215-2Pin_3.2x1.5mm")
    C("C24", "100n", "+3V3", "GND")
    R("R21", "10k", "+3V3", "RTC_INT_N")

    s.block("11. Portas A, B e C (Grove, 5 V como o StackChan)",
            "A = I2C do sistema (mesmo barramento do pescoco: um modulo travado no SDA trava a base tambem); "
            "B = IO3/IO9 (ADC1); C = UART, IO7 RX e IO46 TX (pino 1 e o RX do ESP). Sinais em 3,3 V com 100 R em "
            "serie nas portas B e C e SRV05-4 contra ESD. 5 V pelo MT3608 a partir do VSYS (0,6 x (1 + 73,2k/10k) "
            "= 4,99 V) e chave TPS2051C de 0,5 A com limite de corrente; os dois ligam pelo AW9523B (P1_5), "
            "desligados no boot.")
    s.add("Regulator_Switching:MT3608", "U11", "MT3608", {
        1: "P5V_SW", 2: "GND", 3: "P5V_FB", 4: "PORT_PWR_EN", 5: "VSYS", 6: None})
    s.add("Device:L", "L2", "22u 1.5A", {1: "VSYS", 2: "P5V_SW"}, "Inductor_SMD:L_Taiyo-Yuden_NR-40xx")
    SCHOTTKY("D3", "P5V_BOOST", "P5V_SW")
    R("R22", "73.2k 1%", "P5V_BOOST", "P5V_FB")
    R("R23", "10k 1%", "P5V_FB", "GND")
    C("C25", "10u 10V", "VSYS", "GND", C0805)
    C("C26", "22u 10V", "P5V_BOOST", "GND", C0805)
    FLAG("#FLG6", "P5V_BOOST")
    s.add("Power_Management:TPS2051CDBV", "U12", "TPS2051CDBVR", {
        1: "PORT_5V", 2: "GND", 3: "PORT_FLT_N", 4: "PORT_PWR_EN", 5: "P5V_BOOST"})
    R("R24", "10k", "+3V3", "PORT_FLT_N")
    C("C27", "10u 10V", "PORT_5V", "GND", C0805)
    T("TP6", "PORT_5V")
    T("TP7", "PORT_FLT_N")
    R("R25", "100", "PORTB_IO1", "PB1")
    R("R26", "100", "PORTB_IO2", "PB2")
    R("R27", "100", "PORTC_RX", "PC_RX")
    R("R28", "100", "PORTC_TX", "PC_TX")
    s.add("Power_Protection:SRV05-4", "U13", "SRV05-4", {1: "SCL", 2: "GND", 3: "SDA", 4: "PB1", 5: "+3V3",
                                                        6: "PB2"})
    s.add("Power_Protection:SRV05-4", "U14", "SRV05-4", {1: "PC_RX", 2: "GND", 3: "PC_TX", 4: None, 5: "+3V3",
                                                        6: None})
    s.add("Connector_Generic:Conn_01x04", "J8", "Porta A (I2C)", {1: "SCL", 2: "SDA", 3: "PORT_5V", 4: "GND"},
          ph(4))
    s.add("Connector_Generic:Conn_01x04", "J9", "Porta B (GPIO)", {1: "PB1", 2: "PB2", 3: "PORT_5V", 4: "GND"},
          ph(4))
    s.add("Connector_Generic:Conn_01x04", "J10", "Porta C (UART)", {1: "PC_RX", 2: "PC_TX", 3: "PORT_5V",
                                                                   4: "GND"}, ph(4))
    return s


# ---------------------------------------------------------------- port board
def portboard():
    s = Schematic("placa-portas", "NoiseBot v3 - placa de portas (traseira)", "0.2",
                  comments=["Fica em pe atras do painel traseiro: USB-C de carga. As portas Grove foram para a cabeca",
                            "Gerado por hardware/tools/gen_boards.py - editar o script, nao este arquivo"],
                  libs=libs(), paper="A4", width=280)
    s.block("Carga", "Rd de 5,1 k em CC1 e CC2: sem eles o carregador USB-C nao entrega 5 V.")
    s.add("Connector:USB_C_Receptacle_PowerOnly_6P", "J1", "USB-C 5V 3A", {
        "A9": "VBUS_IN", "B9": "VBUS_IN", "A12": "GND", "B12": "GND", "A5": "CC1", "B5": "CC2", "S1": "GND"},
        "Connector_USB:USB_C_Receptacle_GCT_USB4125-xx-x_6P_TopMnt_Horizontal")
    s.add("Device:R", "R1", "5.1k 1%", {1: "CC1", 2: "GND"}, R0603)
    s.add("Device:R", "R2", "5.1k 1%", {1: "CC2", 2: "GND"}, R0603)
    s.add("Connector_Generic:Conn_01x04", "J4", "Placa da base", {
        1: "VBUS_IN", 2: "VBUS_IN", 3: "GND", 4: "GND"}, xh(4))
    return s


def write_project(folder, name, libs_used):
    os.makedirs(folder, exist_ok=True)
    pro = {"meta": {"filename": f"{name}.kicad_pro", "version": 3},
           "schematic": {"legacy_lib_dir": "", "legacy_lib_list": []},
           "sheets": [], "text_variables": {}}
    with open(os.path.join(folder, f"{name}.kicad_pro"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(pro, f, indent=2)
    rows = ['(lib (name "NB3")(type "KiCad")(uri "${KIPRJMOD}/../lib/NB3.kicad_sym")(options "")(descr "NB3"))']
    for lib in sorted(libs_used - {"NB3"}):
        rows.append(f'(lib (name "{lib}")(type "KiCad")(uri "${{KICAD9_SYMBOL_DIR}}/{lib}.kicad_sym")'
                    f'(options "")(descr ""))')
    with open(os.path.join(folder, "sym-lib-table"), "w", encoding="utf-8", newline="\n") as f:
        f.write("(sym_lib_table\n  (version 7)\n  " + "\n  ".join(rows) + "\n)\n")


def main():
    os.makedirs(os.path.dirname(LIB), exist_ok=True)
    write_symbol_lib(LIB, custom_symbols())
    for name, build in (("placa-mae", motherboard), ("placa-portas", portboard),
                        ("placa-cabeca", headboard)):
        sch = build()
        folder = os.path.join(HW, name)
        used = {p.lib_id.split(":")[0] for b in sch.blocks for p in b["parts"]}
        write_project(folder, name, used)
        h = sch.save(os.path.join(folder, f"{name}.kicad_sch"))
        n = sum(len(b["parts"]) for b in sch.blocks)
        print(f"{name}: {n} symbols, layout height {h:.0f} mm")


if __name__ == "__main__":
    main()

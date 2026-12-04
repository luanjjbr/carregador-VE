"""Gera simulacao/EVSE/circuito_evse_bancada.sim1 (SimulIDE 1.1.0-SR2).

Mega EVSE (firmware/EVSE_Mega) + frente analógica da placa (Sheet_PCBCharger
REV 1.0) ligada ao Mega da Bancada (veículo), copiado de
simulacao/Bancada/circuito_bancada_mega_placa.sim1 sem a "estação" de lá
(WaveGen +-12 V + 1 kΩ do CP e 3,3 V + 470 Ω do PP), que aqui é o próprio EVSE.

Uso (na raiz do repositório):  python simulacao/EVSE/gerar_circuito_evse.py
Gera os dois arquivos: (a) circuito_evse_bancada.sim1 (EVSE na COM1, testes do EVSE)
e (b) circuito_evse_bancada_devsandbox.sim1 (Bancada na COM1, app DevSandbox).
"""
import re
import xml.etree.ElementTree as ET
from pathlib import Path

AQUI = Path(__file__).resolve().parent
ORIGEM = AQUI.parent / "Bancada" / "circuito_bancada_mega_placa.sim1"
SAIDAS = {"evse": AQUI / "circuito_evse_bancada.sim1",                 # (a) EVSE na COM1
          "devsandbox": AQUI / "circuito_evse_bancada_devsandbox.sim1",  # (b) Bancada na COM1
          # Diagnóstico E2: igual ao (a), com o .hex de diag/montar_evse_diag.py
          "diag": AQUI / "diag" / "circuito_evse_bancada_diag.sim1"}
HEX_EVSE = "../../firmware/EVSE_Mega/build/simulacao/EVSE_Mega.ino.hex"
HEX_EVSE_DIAG = "evse_status/build/hex/EVSE_Mega.ino.hex"  # relativo a diag/

# Itens da "estação" da Bancada que o EVSE substitui.
REMOVER = {"V-EST-CP", "R-EST-CP", "V-EST-PP", "R-EST-PP"}

COMUNS = {"mainComp": "false", "Show_Val": "false", "hflip": "1", "vflip": "1",
          "idLabPos": "-16,-24", "labelrot": "0", "valLabPos": "-16,20", "valLabRot": "0"}


class Gerador:
    def __init__(self):
        self.itens = []
        self.n = 0
        # Deslocamento do bloco atual. O SimulIDE só mostra ~x +-1600 / y +-1200:
        # o EVSE fica abaixo da Bancada (y 600..1200), em blocos.
        self.dx = 0
        self.dy = 0

    def bloco(self, dx, dy):
        self.dx, self.dy = dx, dy

    def _id(self, prefixo):
        self.n += 1
        return f"{prefixo}-{self.n}"

    def item(self, tipo, cid, x, y, rot=0, label=None, show_id="false", **props):
        a = {"itemtype": tipo, "CircId": cid}
        a.update(COMUNS)
        a.update({"Show_id": show_id, "Pos": f"{x + self.dx},{y + self.dy}", "rotation": str(rot),
                  "label": label or cid})
        a.update(props)
        self.itens.append(("item", a, None))
        return cid

    def fio(self, ini, fim, pontos):
        self.n += 1
        self.itens.append(("item", {"itemtype": "Connector", "uid": f"E-Con-{self.n}",
                                    "startpinid": ini, "endpinid": fim,
                                    "pointList": ",".join(f"{int(px + self.dx)},{int(py + self.dy)}" for px, py in pontos)},
                           None))

    # --- redes ---------------------------------------------------------------
    def tunel(self, rede, x, y, rot):
        cid = self._id("E-T")
        self.item("Tunnel", cid, x, y, rot, Name=rede, IsBus="false")
        return f"{cid}-pin"

    def terra(self, x, y):
        """Terra com o pino em (x, y)."""
        cid = self._id("E-G")
        self.item("Ground", cid, x, y + 16)
        return f"{cid}-Gnd"

    def ligar(self, pino, px, py, rede, lado):
        """Liga o pino (px, py) à rede. lado = -1 (sai para a esquerda) ou +1."""
        ox = px + 16 * lado
        if rede == "GND":
            g = self.terra(ox, py)
            self.fio(pino, g, [(px, py), (ox, py)])
        elif rede.startswith("V:"):  # fonte DC dedicada (ex.: V:5)
            v = rede[2:]
            cid = self._id("E-V")
            # Fixed Voltage: outnod em Pos+16 (rot 0) ou Pos-16 (rot 180)
            if lado < 0:
                self.item("Fixed Voltage", cid, px - 48, py, 0, label=f"+{v} V",
                          Voltage=f"{v} V", Out="true")
                self.fio(pino, f"{cid}-outnod", [(px, py), (px - 32, py)])
            else:
                self.item("Fixed Voltage", cid, px + 48, py, 180, label=f"+{v} V",
                          Voltage=f"{v} V", Out="true")
                self.fio(pino, f"{cid}-outnod", [(px, py), (px + 32, py)])
        else:
            t = self.tunel(rede, ox, py, 0 if lado < 0 else 180)
            self.fio(pino, t, [(px, py), (ox, py)])

    # --- componentes -----------------------------------------------------------
    def bipolo(self, tipo, cid, x, y, rede_l, rede_r, label, **props):
        cid = "E-" + cid  # evita colisão com os CircId da Bancada (R36, RLY1...)
        self.item(tipo, cid, x, y, label=label, show_id="true", **props)
        self.ligar(f"{cid}-lPin", x - 16, y, rede_l, -1)
        self.ligar(f"{cid}-rPin", x + 16, y, rede_r, +1)

    def resistor(self, cid, x, y, ohms, a, b, label=None):
        self.bipolo("Resistor", cid, x, y, a, b, label or f"{cid} {ohms}", Resistance=f"{ohms}Ω")

    def capacitor(self, cid, x, y, cap, a, b):
        self.bipolo("Capacitor", cid, x, y, a, b, f"{cid} {cap}F", ShowProp="Capacitance",
                    Capacitance=f"{cap}F", Resistance="1e-06 Ω", InitVolt="0 V", ReaStep="0 ns")

    def opamp(self, cid, x, y, ninv, inv, saida, label, vpos="12", vneg="-12"):
        cid = "E-" + cid  # evita colisão com os CircId da Bancada (R36, RLY1...)
        self.item("opAmp", cid, x, y, label=label, show_id="true", Gain="1000",
                  Out_Imped="1e-14 Ω", Power_Pins="false", Switch_Pins="false",
                  Volt_Pos=f"{vpos} V", Volt_Neg=f"{vneg} V")
        self.ligar(f"{cid}-inputNinv", x - 24, y - 8, ninv, -1)
        self.ligar(f"{cid}-inputInv", x - 24, y + 8, inv, -1)
        self.ligar(f"{cid}-output", x + 24, y, saida, +1)

    def fonte_onda(self, cid, x, y, rede, label, semi, meio, freq="60 Hz"):
        cid = "E-" + cid  # evita colisão com os CircId da Bancada (R36, RLY1...)
        self.item("WaveGen", cid, x, y, label=label, show_id="true", Out="true", Running="true",
                  Wave_Type="Sine", Freq=freq, Phase="0 _º", Steps="100 _Steps", Duty="50 _%",
                  Always_On="false", Bipolar="false", Floating="false",
                  Semi_Ampli=f"{semi} V", Mid_Volt=f"{meio} V")
        self.ligar(f"{cid}-outnod", x + 16, y, rede, +1)

    def fonte_dc(self, cid, x, y, volts, rede, label):
        cid = "E-" + cid  # evita colisão com os CircId da Bancada (R36, RLY1...)
        self.item("Fixed Voltage", cid, x, y, label=label, show_id="true",
                  Voltage=f"{volts} V", Out="true")
        self.ligar(f"{cid}-outnod", x + 16, y, rede, +1)

    def voltimetro(self, cid, x, y, rede, label):
        cid = "E-" + cid  # evita colisão com os CircId da Bancada (R36, RLY1...)
        self.item("Voltimeter", cid, x, y, label=label, show_id="true")
        self.ligar(f"{cid}-lPin", x - 8, y + 16, rede, -1)
        self.ligar(f"{cid}-rPin", x + 8, y + 16, "GND", +1)

    def rele(self, cid, x, y, bobina, comum, na, label):
        cid = "E-" + cid  # evita colisão com os CircId da Bancada (R36, RLY1...)
        self.item("RelaySPST", cid, x, y, label=label, show_id="true", Norm_Close="false",
                  DT="false", Poles="1", IOn="0.02 A", IOff="0.01 A", Inductance="0.1 H",
                  Rcoil="100 Ω", ReaStep="0 ns")
        self.ligar(f"{cid}-inductor-lPin", x - 16, y, bobina, -1)
        self.ligar(f"{cid}-inductor-rPin", x + 16, y, "GND", +1)
        self.ligar(f"{cid}-pinP2", x - 16, y - 16, comum, -1)
        self.ligar(f"{cid}-switch0pinN", x + 16, y - 16, na, +1)


def ypos_analogico(n):
    return 168 - 8 * n  # A0 = 168 ... A9 = 96 (Mega.package)


def montar_evse(g):
    X, Y = 1500, -200  # Mega EVSE
    mega = "Mega-2"  # o prefixo do CircId define o subcircuito (Mega)
    a = {"itemtype": "Subcircuit", "CircId": mega}
    a.update(COMUNS)
    g.bloco(-1800, 840)  # Mega EVSE, serial e encoder
    a.update({"Show_id": "true", "Pos": f"{X + g.dx},{Y + g.dy}", "rotation": "0",
              "label": "Mega EVSE (firmware/EVSE_Mega)", "idLabPos": "40,-40",
              "Logic_Symbol": "false"})
    g.itens.append(("item", a, {"MainCompId": "mega2560-63", "Frequency": "16 MHz",
                                "Program": HEX_EVSE, "Auto_Load": "true", "saveEepr": "true",
                                "MainMcu": "true", "SerialMon": "-1"}))

    # Pinos do Mega EVSE (esquerda: x = X+8; direita: x = X+152)
    esquerda = {"2": ("E_RELE", 136), "8": ("E_SW", 192), "9": ("E_DT", 200),
                "10": ("E_CLK", 208), "11": ("E_D11", 216)}
    for pino, (rede, yp) in esquerda.items():
        g.ligar(f"{mega}-{pino}", X + 8, Y + yp, rede, -1)
    direita = {"A0": "E_A0", "A1": "E_A1", "A2": "E_2V5B", "A3": "E_A3", "A5": "E_A5",
               "A6": "E_A6", "A7": "E_2V5", "A8": "E_2V5B", "A9": "E_A9"}
    for pino, rede in direita.items():
        g.ligar(f"{mega}-{pino}", X + 152, Y + ypos_analogico(int(pino[1:])), rede, +1)
    g.ligar(f"{mega}-GND0", X + 8, Y + 240, "GND", -1)

    # Pinos 0/1 em redes; montar_serial() decide se vão à COM1 ou a este terminal.
    g.ligar(f"{mega}-0", X + 8, Y + 120, "EVSE_RX", -1)
    g.ligar(f"{mega}-1", X + 8, Y + 128, "EVSE_TX", -1)

    g.bloco(-2312, 1220)  # geração e medição do CP
    # --- Geração do CP: D11 -> R13 -> U11.1 (comparador vs 2,5 V) -> R10 1k -> CP
    g.resistor("R13", 860, -600, "10 ", "E_D11", "E_U11P")
    g.resistor("R9", 860, -552, "10 k", "V:5", "E_REF25C")
    g.resistor("R11", 860, -504, "10 k", "E_REF25C", "GND")
    g.opamp("U11A", 1060, -584, "E_U11P", "E_REF25C", "E_CPOUT", "U11.1 TL072 comparador +-12 V")
    g.resistor("R10", 1260, -584, "1 k", "E_CPOUT", "CP", "R10 1k (R1 da norma)")
    g.capacitor("C18", 1260, -536, "1 n", "CP", "GND")

    # --- Medição do CP: ADC_VA = 2,5 + 0,206 x V_CP
    g.resistor("R14", 860, -424, "100 k", "CP", "E_DIV1")
    g.resistor("R15", 1060, -424, "27 k", "E_DIV1", "E_DIV")
    g.resistor("R18", 1260, -424, "33 k", "E_DIV", "GND")
    g.opamp("U11B", 1060, -360, "E_DIV", "E_BUF", "E_BUF", "U11.2 buffer")
    g.resistor("R19", 860, -296, "10 k", "E_BUF", "E_SUMP")
    g.resistor("R24", 1060, -296, "10 k", "E_2V5", "E_SUMP")
    g.opamp("U13A", 1060, -232, "E_SUMP", "E_SUMN", "E_SUMO", "U13.1 somador ganho 2")
    g.resistor("R16", 860, -168, "10 k", "E_SUMN", "GND")
    g.resistor("R20", 1060, -168, "10 k", "E_SUMN", "E_SUMO")
    g.resistor("R23", 1260, -232, "10 ", "E_SUMO", "E_A5")
    g.capacitor("C22", 1260, -184, "100 n", "E_A5", "GND")

    g.bloco(-1800, 840)
    # --- Encoder: pull-ups externos 10k (R44 CLK, R43 DT, R42 SW)
    g.resistor("R44", 1260, 0, "10 k", "V:5", "E_CLK")
    g.resistor("R43", 1260, 48, "10 k", "V:5", "E_DT")
    g.resistor("R42", 1260, 96, "10 k", "V:5", "E_SW")

    g.bloco(-700, 864)  # referências
    # --- Referências: +2V5BUFF (A7) e +2V5BUFF2 (A8), +2V495 (A9)
    g.resistor("R6", 1840, -264, "10 k", "V:5", "E_2V5DIV")
    g.resistor("R4", 1840, -216, "10 k", "E_2V5DIV", "GND")
    g.opamp("U1B", 2040, -248, "E_2V5DIV", "E_2V5", "E_2V5", "U1.2 +2V5BUFF")
    g.opamp("U1A", 2040, -168, "E_2V5DIV", "E_2V5B", "E_2V5B", "U1.1 +2V5BUFF2")
    g.fonte_dc("U5", 1820, -104, "2.495", "E_A9", "U5 TL431 +2V495")

    g.bloco(-1400, 680)  # PP, +14 V, rede, TC e relé
    # --- PP: R17 470 R para +5 V, R21 10 R + C21 100 nF até o A6
    g.resistor("R17", 1840, -40, "470 ", "V:5", "PP", "R17 470 (pull-up PP)")
    g.resistor("R21", 2040, -40, "10 ", "PP", "E_A6")
    g.capacitor("C21", 2040, 8, "100 n", "E_A6", "GND")

    # --- +14 V / 11 (R7 100k, R8 10k)
    g.resistor("R7", 1840, 72, "100 k", "V:14", "E_A3")
    g.resistor("R8", 2040, 72, "10 k", "E_A3", "GND")

    # --- Rede: ADC_VGRID = 2,5 V + VtrAC x 5/70 (2,45 V de pico -> ~216 V no firmware)
    g.fonte_onda("VGRID", 1820, 136, "E_A0", "Rede ADC_VGRID 60 Hz 2,5+-2,45 V", "2.45", "2.5")

    # --- TC de fase: corrente só com o relé fechado (contato do relé D2)
    #     1,2 V de pico -> 0,849 V RMS -> 7,6 A com -DRELACAO_TC_IFASE=4000
    g.fonte_onda("IFASE", 1820, 200, "E_IFONTE", "TC fase 60 Hz 2,5+-1,2 V (7,6 A)", "1.2", "2.5")
    g.rele("RLY1", 2040, 264, "E_RELE", "E_A1", "E_IFONTE", "RLY1/RLY2 (D2) fase+neutro")
    g.resistor("R36", 1840, 312, "100 k", "E_2V5B", "E_A1", "R_TC (sem corrente = 2,5 V)")

    # --- Indicador do relé (LED_RED3)
    g.resistor("R_LED", 1840, 376, "330 ", "E_RELE", "E_LED", "R LED 330")
    g.bipolo("Led", "LED3", 2040, 376, "E_LED", "GND", "LED3 RELE FECHADO", Color="Red",
             Grounded="false", Threshold="2.4 V", MaxCurrent="0.03 A", Resistance="0.6 Ω")

    # --- Voltímetros
    g.bloco(-700, 864)
    g.voltimetro("V-ADC-VA", 1840, -320, "E_A5", "V_ADC_VA (A5)")
    g.bloco(-1400, 680)
    g.voltimetro("V-A1", 2240, 216, "E_A1", "V_ADC_IFASE (A1)")


def montar_serial(g, modo):
    """Só UM Mega usa o SerialPort COM1 (par HHD COM1 <-> COM2); o outro fica
    num SerialTerm do SimulIDE (9600). Há um único SerialPort no circuito.

    modo "evse"       -> EVSE na COM1 (testes por script na COM2);
                         Bancada no terminal "SERIAL BANCADA".
    modo "devsandbox" -> Bancada na COM1 (app DevSandbox na COM2);
                         EVSE no terminal "SERIAL EVSE".
    """
    g.bloco(0, 0)
    # Bancada (Mega-1): pinos 0/1 nas redes BANCADA_RX / BANCADA_TX
    g.ligar("Mega-1-0", 8, 120, "BANCADA_RX", -1)
    g.ligar("Mega-1-1", 8, 128, "BANCADA_TX", -1)
    if modo in ("evse", "diag"):
        com, outro = "EVSE", "BANCADA"
        g.item("SerialTerm", "TERM-BANCADA", -200, -96, label="SERIAL BANCADA 9600",
               show_id="true", hflip="-1", Baudrate="9600 _Bauds", DataBits="8 _Bits",
               StopBits="1 _Bits", SerialMon="true")
        term, tx, rx = "TERM-BANCADA", (-176, -104), (-176, -88)
    else:
        com, outro = "BANCADA", "EVSE"
        x, y = 1500 - 1800 - 80, -200 + 840 + 128  # ao lado do Mega EVSE
        g.item("SerialTerm", "TERM-EVSE", x, y, label="SERIAL EVSE 9600", show_id="true",
               hflip="-1", Baudrate="9600 _Bauds", DataBits="8 _Bits", StopBits="1 _Bits",
               SerialMon="true")
        term, tx, rx = "TERM-EVSE", (x + 24, y - 8), (x + 24, y + 8)
    # SerialPort-1 (BRIDGE_COM1): pin0 = TX para o RX do Mega, pin1 = RX do TX do Mega
    g.ligar("SerialPort-1-pin0", -240, -208, f"{com}_RX", -1)
    g.ligar("SerialPort-1-pin1", -240, -192, f"{com}_TX", -1)
    # SerialTerm: pin0 = TX para o RX do Mega, pin1 = RX do TX do Mega
    g.ligar(f"{term}-pin0", tx[0], tx[1], f"{outro}_RX", +1)
    g.ligar(f"{term}-pin1", rx[0], rx[1], f"{outro}_TX", +1)


def gerar(modo):
    # O SimulIDE grava "&#x3D" sem ";" no rótulo do osciloscópio: corrige para o parser.
    texto_origem = re.sub(r"&#x3D(?!;)", "=", ORIGEM.read_text(encoding="utf-8"))
    raiz = ET.fromstring(texto_origem)
    removidos_pinos = tuple(f"{r}-" for r in REMOVER)
    novo = ET.Element("circuit", raiz.attrib)
    for it in raiz.findall("item"):
        cid = it.get("CircId")
        if cid in REMOVER:
            continue
        if it.get("itemtype") == "Connector" and (
                it.get("startpinid", "").startswith(removidos_pinos) or
                it.get("endpinid", "").startswith(removidos_pinos)):
            continue
        # Fios diretos Mega-1 <-> BRIDGE_COM1: refeitos por túneis em montar_serial()
        if it.get("itemtype") == "Connector" and {it.get("startpinid"), it.get("endpinid")} & {
                "SerialPort-1-pin0", "SerialPort-1-pin1"}:
            continue
        if cid == "Mega-1":
            it.set("label", "Mega VEICULO (firmware/Bancada) COM1")
            it.find("mainCompProps").set("MainMcu", "false")
        if cid == "SerialPort-1":
            it.set("label", "BANCADA_COM1")
        novo.append(it)

    g = Gerador()
    montar_evse(g)
    montar_serial(g, modo)
    for _, attrs, filho in g.itens:
        el = ET.SubElement(novo, "item", attrs)
        if filho:
            ET.SubElement(el, "mainCompProps", filho)

    if modo == "diag":  # arquivo em diag/: caminhos relativos um nível acima
        for props in novo.iter("mainCompProps"):
            prog = props.get("Program", "")
            props.set("Program", HEX_EVSE_DIAG if prog == HEX_EVSE else "../" + prog)

    # Checagem nível 1: CircId único, Ground presente, pinos apontam para CircId existente.
    ids = [i.get("CircId") for i in novo.findall("item") if i.get("CircId")]
    assert len(ids) == len(set(ids)), "CircId duplicado"
    assert any(i.get("itemtype") == "Ground" for i in novo.findall("item"))
    for c in novo.findall("item[@itemtype='Connector']"):
        for k in ("startpinid", "endpinid"):
            assert any(c.get(k).startswith(i + "-") for i in ids), c.get(k)

    ET.indent(novo, space="")
    texto = ET.tostring(novo, encoding="unicode").replace("><item", ">\n<item")
    assert len(novo.findall("item[@itemtype='SerialPort']")) == 1, "mais de um SerialPort (COM1)"
    SAIDAS[modo].write_text(texto + "\n", encoding="utf-8")
    print(f"OK: {SAIDAS[modo].name} ({len(ids)} componentes)")


def main():
    for modo in SAIDAS:
        gerar(modo)


if __name__ == "__main__":
    main()

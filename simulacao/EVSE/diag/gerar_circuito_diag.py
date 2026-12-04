"""Gera diag/circuito_diag_rx_adc.sim1 (E1): Mega + BRIDGE_COM1 + terra.

Itens copiados de simulacao/Bancada/circuito_bancada_mega_placa.sim1 (comprovados
no SimulIDE 1.1.0-SR2). Uso: python simulacao/EVSE/diag/gerar_circuito_diag.py [--sem-adc | --sem-carga]
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

AQUI = Path(__file__).resolve().parent
ORIGEM = AQUI.parent.parent / "Bancada" / "circuito_bancada_mega_placa.sim1"
VARIANTES = {"--sem-adc": "sem_adc", "--sem-carga": "sem_carga"}
VARIANTE = next((v for k, v in VARIANTES.items() if k in sys.argv), "")
HEX = f"rx_adc/build/{VARIANTE}/rx_adc.ino.hex" if VARIANTE else "rx_adc/build/rx_adc.ino.hex"


def main():
    raiz = ET.fromstring(re.sub(r"&#x3D(?!;)", "=", ORIGEM.read_text(encoding="utf-8")))
    novo = ET.Element("circuit", raiz.attrib)
    for it in raiz.findall("item"):
        if it.get("CircId") in ("Mega-1", "SerialPort-1"):
            novo.append(it)
    mega = novo.find("item[@CircId='Mega-1']")
    mega.set("label", "Mega DIAG E1" + (f" ({VARIANTE})" if VARIANTE else ""))
    mega.find("mainCompProps").set("Program", HEX)
    mega.find("mainCompProps").set("MainMcu", "true")
    ET.SubElement(novo, "item", {"itemtype": "Ground", "CircId": "Ground-1", "mainComp": "false",
                                 "Show_id": "false", "Show_Val": "false", "Pos": "-24,256",
                                 "rotation": "0", "hflip": "1", "vflip": "1", "label": "Ground-1"})
    fios = [("Mega-1-0", "SerialPort-1-pin0", "8,120,-16,120,-16,-152,-256,-152,-256,-208,-240,-208"),
            ("Mega-1-1", "SerialPort-1-pin1", "8,128,-24,128,-24,-144,-248,-144,-248,-192,-240,-192"),
            ("Mega-1-GND0", "Ground-1-Gnd", "8,240,-24,240")]
    for n, (a, b, pts) in enumerate(fios, 1):
        ET.SubElement(novo, "item", {"itemtype": "Connector", "uid": f"Connector-{n}",
                                     "startpinid": a, "endpinid": b, "pointList": pts})
    ET.indent(novo, space="")
    saida = AQUI / "circuito_diag_rx_adc.sim1"
    saida.write_text(ET.tostring(novo, encoding="unicode").replace("><item", ">\n<item") + "\n",
                     encoding="utf-8")
    print(f"OK: {saida.name} ({HEX})")


if __name__ == "__main__":
    main()

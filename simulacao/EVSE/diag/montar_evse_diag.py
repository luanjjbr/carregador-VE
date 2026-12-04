"""Monta e compila o build de diagnóstico E2 do EVSE (fora do firmware padrão).

Copia firmware/EVSE_Mega/*.ino|*.cpp|*.h + diag/evse_status/diag_status.cpp para
diag/evse_status/build/EVSE_Mega/ e compila com -DRELACAO_TC_IFASE=4000.0f.
Saída: diag/evse_status/build/hex/EVSE_Mega.ino.hex (usado por
diag/circuito_evse_bancada_diag.sim1, gerado por gerar_circuito_evse.py).
Uso (na raiz do repositório): python simulacao/EVSE/diag/montar_evse_diag.py
"""
import shutil
import subprocess
from pathlib import Path

AQUI = Path(__file__).resolve().parent
RAIZ = AQUI.parents[2]
FONTE = RAIZ / "firmware" / "EVSE_Mega"
DESTINO = AQUI / "evse_status" / "build" / "EVSE_Mega"
HEX = AQUI / "evse_status" / "build" / "hex"
CLI = r"C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"


def main():
    if DESTINO.exists():
        shutil.rmtree(DESTINO)
    DESTINO.mkdir(parents=True)
    for arq in FONTE.iterdir():
        if arq.suffix in (".ino", ".cpp", ".h"):
            shutil.copy2(arq, DESTINO / arq.name)
    shutil.copy2(AQUI / "evse_status" / "diag_status.cpp", DESTINO / "diag_status.cpp")
    subprocess.run([CLI, "compile", "-b", "arduino:avr:mega", "--warnings", "all",
                    "--build-property", "compiler.cpp.extra_flags=-DRELACAO_TC_IFASE=4000.0f",
                    "--output-dir", str(HEX), str(DESTINO)], check=True)
    print(f"OK: {HEX / 'EVSE_Mega.ino.hex'}")


if __name__ == "__main__":
    main()

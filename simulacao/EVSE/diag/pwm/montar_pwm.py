"""Monta e compila o teste do PWM do CP com o driver real do firmware.
Uso: python montar_pwm.py   (gera build/pwm_cp/pwm_cp.ino.hex)"""
import pathlib, shutil, subprocess
aqui = pathlib.Path(__file__).resolve().parent
fw = aqui.parents[3] / "firmware" / "EVSE_Mega"
sk = aqui / "build" / "pwm_cp"
if sk.exists():
    shutil.rmtree(sk)
sk.mkdir(parents=True)
shutil.copy(aqui / "pwm_cp_teste.ino.txt", sk / "pwm_cp.ino")
for nome in ["cp_pwm.h", "cp_pwm.cpp", "iec61851.h", "iec61851.cpp",
             "config.h", "pinos.h", "maquina_estados.h"]:
    shutil.copy(fw / nome, sk / nome)
cli = r"C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
subprocess.run([cli, "compile", "--fqbn", "arduino:avr:mega", "--warnings", "all",
                "--output-dir", str(sk), str(sk)], check=True)
print("hex:", sk / "pwm_cp.ino.hex")

import os
import glob
import psutil


def _ler_arquivo(caminho):
    try:
        with open(caminho, "r") as f:
            return f.read().strip()
    except OSError:
        return None


def ler_temperatura_cpu():
    valor = _ler_arquivo("/sys/class/thermal/thermal_zone0/temp")
    if valor:
        try:
            return float(valor) / 1000.0
        except ValueError:
            pass
    return None


def ler_rpm_cooler():
    for hwmon in glob.glob("/sys/class/hwmon/hwmon*"):
        arq = os.path.join(hwmon, "fan1_input")
        if os.path.exists(arq):
            valor = _ler_arquivo(arq)
            if valor and valor.isdigit():
                return int(valor)
    return None


def ler_uso_cores():
    return psutil.cpu_percent(interval=None, percpu=True)

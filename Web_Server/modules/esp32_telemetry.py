import os
import glob
import json
import time
import threading

try:
    import serial
except ImportError:
    serial = None
import config

dados_esp32 = {
    "payload": None,
    "recebido_em": 0.0,
    "porta": "",
    "erro": "Aguardando telemetria...",
}
lock_esp32 = threading.Lock()


def _esp32_set(**campos):
    with lock_esp32:
        dados_esp32.update(campos)


def loop_esp32():
    if serial is None:
        _esp32_set(erro="pyserial não instalado (pip install pyserial).")
        return

    while True:
        ser = None
        try:
            candidatas = [config.ESP32_PORT] + [
                p for p in sorted(glob.glob("/dev/ttyACM*")) if p != config.ESP32_PORT
            ]
            for porta in candidatas:
                try:
                    ser = serial.Serial(porta, config.ESP32_BAUD, timeout=1.0)
                    break
                except (serial.SerialException, OSError):
                    ser = None

            if ser is None:
                _esp32_set(porta="", erro="ESP32 não encontrada na USB.")
                time.sleep(2)
                continue

            ser.reset_input_buffer()
            _esp32_set(porta=ser.port, erro="")
            print(f"[ESP32] Conectada em {ser.port} @ {config.ESP32_BAUD} bps")

            while True:
                linha = ser.readline().decode("utf-8", errors="ignore").strip()
                if not linha:
                    continue
                if linha.startswith("{") and linha.endswith("}"):
                    try:
                        dados = json.loads(linha)
                        if isinstance(dados, dict):
                            _esp32_set(
                                payload=dados, recebido_em=time.monotonic(), erro=""
                            )
                    except ValueError:
                        continue
        except (serial.SerialException, OSError) as e:
            _esp32_set(porta="", erro="Cabo USB desconectado ou ESP reiniciando...")
        finally:
            if ser is not None:
                try:
                    ser.close()
                except Exception:
                    pass
        time.sleep(1.5)


# Thread iniciada com .start
thread_esp32 = threading.Thread(target=loop_esp32, daemon=True)
thread_esp32.start()


def get_esp32_status():
    with lock_esp32:
        info = dict(dados_esp32)
    tem_dados = info["payload"] is not None
    idade = (time.monotonic() - info["recebido_em"]) if tem_dados else None
    return {
        "online": bool(tem_dados and idade <= config.ESP32_TIMEOUT_S),
        "idade": idade,
        "porta": info["porta"],
        "erro": info["erro"],
        "dados": info["payload"],
    }

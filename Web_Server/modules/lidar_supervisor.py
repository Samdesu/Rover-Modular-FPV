import os
import time
import psutil
import tempfile
import atexit
import subprocess
import threading
import config

cache_lidar = {"mtime_ns": 0, "bytes": None}
lock_lidar = threading.Lock()

LIDAR_LOG = os.path.join(tempfile.gettempdir(), "lidar_map_generator.log")
LIDAR_GRACE_S = 10.0
LIDAR_STALE_S = 8.0
LIDAR_RESTART_S = 5.0

processo_lidar = None
estado_lidar = {"processo_rodando": False, "externo": False, "erro": ""}
lock_estado_lidar = threading.Lock()


def _lidar_set(**campos):
    with lock_estado_lidar:
        estado_lidar.update(campos)


def lidar_externo_rodando():
    alvo = os.path.basename(config.LIDAR_BIN)[:15]
    meu_pid = processo_lidar.pid if processo_lidar is not None else -1
    for proc in psutil.process_iter(["name", "pid"]):
        try:
            if proc.info["pid"] != meu_pid and (proc.info["name"] or "") == alvo:
                return True
        except psutil.Error:
            continue
    return False


def parar_processo_lidar():
    global processo_lidar
    proc, processo_lidar = processo_lidar, None
    if proc is None or proc.poll() is not None:
        return
    try:
        proc.terminate()
        proc.wait(timeout=3)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(timeout=3)
    except Exception:
        pass


def loop_lidar():
    global processo_lidar
    iniciado_em = 0.0
    proxima_tentativa = 0.0
    while True:
        try:
            agora = time.monotonic()
            porta = os.path.exists(config.LIDAR_PORT)
            rodando = processo_lidar is not None and processo_lidar.poll() is None
            if processo_lidar is not None and not rodando:
                codigo = processo_lidar.returncode
                processo_lidar = None
                if porta:
                    proxima_tentativa = agora + LIDAR_RESTART_S
                    _lidar_set(erro=f"LiDAR encerrou ({codigo}). Reiniciando...")
            elif rodando and not porta:
                parar_processo_lidar()
                rodando = False
                _lidar_set(erro="")
            elif rodando and (agora - iniciado_em) > LIDAR_GRACE_S:
                try:
                    idade = time.time() - os.stat(config.LIDAR_MAP_PATH).st_mtime
                except OSError:
                    idade = None
                if idade is None or idade > LIDAR_STALE_S:
                    parar_processo_lidar()
                    rodando = False
                    proxima_tentativa = agora + LIDAR_RESTART_S
                    _lidar_set(erro="Mapa LiDAR travado. Reiniciando...")

            if porta and not rodando and agora >= proxima_tentativa:
                if lidar_externo_rodando():
                    _lidar_set(externo=True, erro="")
                elif not (
                    os.path.isfile(config.LIDAR_BIN)
                    and os.access(config.LIDAR_BIN, os.X_OK)
                ):
                    _lidar_set(
                        externo=False,
                        erro=f"Executável LiDAR não encontrado: {config.LIDAR_BIN}",
                    )
                    proxima_tentativa = agora + LIDAR_RESTART_S
                else:
                    time.sleep(1)
                    try:
                        with open(LIDAR_LOG, "w") as log:
                            processo_lidar = subprocess.Popen(
                                [config.LIDAR_BIN, config.LIDAR_PORT],
                                cwd=os.path.dirname(config.LIDAR_BIN) or None,
                                stdin=subprocess.DEVNULL,
                                stdout=log,
                                stderr=subprocess.STDOUT,
                            )
                        iniciado_em = time.monotonic()
                        _lidar_set(externo=False, erro="")
                    except OSError as e:
                        _lidar_set(externo=False, erro=f"Erro ao iniciar LiDAR: {e}")
                        proxima_tentativa = agora + LIDAR_RESTART_S
            elif not porta:
                _lidar_set(externo=False)

            _lidar_set(
                processo_rodando=(
                    processo_lidar is not None and processo_lidar.poll() is None
                )
            )
        except Exception as e:
            print(f"[LIDAR] Erro no supervisor: {e}")
        time.sleep(2)


atexit.register(parar_processo_lidar)

# Thread iniciada com .start()
thread_lidar = threading.Thread(target=loop_lidar, daemon=True)
thread_lidar.start()


def get_lidar_status():
    porta = os.path.exists(config.LIDAR_PORT)
    try:
        idade = time.time() - os.stat(config.LIDAR_MAP_PATH).st_mtime
    except OSError:
        idade = None
    ativo = idade is not None and idade <= config.LIDAR_TIMEOUT_S
    with lock_estado_lidar:
        est = dict(estado_lidar)

    if ativo:
        msg = "LiDAR ativo" + (" (programa externo)" if est["externo"] else "")
    elif est["erro"]:
        msg = est["erro"]
    elif not porta:
        msg = f"LiDAR não detectado — conecte o cabo USB ({config.LIDAR_PORT})."
    elif est["processo_rodando"] or est["externo"]:
        msg = "LiDAR detectado — aguardando o primeiro mapa..."
    else:
        msg = "LiDAR detectado — iniciando programa..."

    return {
        "ativo": ativo,
        "porta_presente": porta,
        "processo_rodando": est["processo_rodando"],
        "externo": est["externo"],
        "erro": est["erro"],
        "mensagem": msg,
    }


def get_lidar_frame():
    try:
        st = os.stat(config.LIDAR_MAP_PATH)
    except OSError:
        return None, 503

    if time.time() - st.st_mtime > config.LIDAR_TIMEOUT_S:
        return None, 503

    with lock_lidar:
        if st.st_mtime_ns != cache_lidar["mtime_ns"]:
            try:
                with open(config.LIDAR_MAP_PATH, "rb") as f:
                    dados = f.read()
            except OSError:
                dados = None
            if dados and dados.startswith(b"\xff\xd8") and dados.endswith(b"\xff\xd9"):
                cache_lidar["mtime_ns"] = st.st_mtime_ns
                cache_lidar["bytes"] = dados
        frame = cache_lidar["bytes"]

    return frame, 200 if frame else 503

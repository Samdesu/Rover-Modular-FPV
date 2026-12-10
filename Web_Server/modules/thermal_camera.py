import os
import time
import glob
import threading
import numpy as np
import cv2
import config

frame_termico_global = None
lock_termico = threading.Lock()
status_termico = {
    "anomalia": False,
    "local": 0.0,
    "global": 0.0,
    "estado": "desconectada",
}
ultimo_frame_termico = 0.0


def normalizar_16bit_para_8bit(frame_16bit):
    dados = frame_16bit.astype(np.float32)
    v_min = np.min(dados)
    v_max = np.max(dados)
    if v_max - v_min < 1e-3:
        img_8bit = np.zeros(dados.shape, dtype=np.uint8)
    else:
        img_8bit = np.clip(((dados - v_min) / (v_max - v_min)) * 255.0, 0, 255).astype(
            np.uint8
        )
    clahe = cv2.createCLAHE(clipLimit=2.0, tileGridSize=(8, 8))
    return clahe.apply(img_8bit)


def localizar_camera_termica():
    if config.CAMERA_NAME_MATCH:
        for entrada in sorted(glob.glob("/sys/class/video4linux/video*")):
            try:
                with open(os.path.join(entrada, "name"), "r") as f:
                    nome = f.read().strip()
                with open(os.path.join(entrada, "index"), "r") as f:
                    indice = f.read().strip()
            except OSError:
                continue
            if config.CAMERA_NAME_MATCH.lower() in nome.lower() and indice == "0":
                return "/dev/" + os.path.basename(entrada)
        return None
    if str(config.CAMERA_SOURCE).isdigit():
        return (
            int(config.CAMERA_SOURCE)
            if os.path.exists("/dev/video" + str(config.CAMERA_SOURCE))
            else None
        )
    return config.CAMERA_SOURCE if os.path.exists(config.CAMERA_SOURCE) else None


def _termico_set_estado(estado):
    with lock_termico:
        anterior = status_termico.get("estado")
        status_termico["estado"] = estado
    if estado != anterior:
        print(f"[CÂMERA] {anterior} -> {estado}")


def loop_camera_termica():
    global frame_termico_global, ultimo_frame_termico
    while True:
        fonte = localizar_camera_termica()
        if fonte is None:
            _termico_set_estado("desconectada")
            time.sleep(2)
            continue
        _termico_set_estado("abrindo")
        cap = cv2.VideoCapture(fonte, cv2.CAP_V4L2)
        try:
            if not cap.isOpened():
                time.sleep(2)
                continue
            cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
            ret, frame_teste = cap.read()
            if not ret or frame_teste is None:
                time.sleep(2)
                continue
            _termico_set_estado("ativa")
            alt_raw, larg_raw = frame_teste.shape[:2]
            altura_termica = 192 if alt_raw >= 384 else alt_raw
            falhas = 0
            while True:
                inicio = time.time()
                ret, frame_raw = cap.read()
                if not ret or frame_raw is None:
                    falhas += 1
                    if falhas > 40:
                        break
                    time.sleep(0.05)
                    continue
                falhas = 0

                frame_crop = frame_raw[0:altura_termica, 0:larg_raw]
                if frame_crop.dtype == np.uint16:
                    matriz_raw = frame_crop
                elif frame_crop.ndim == 2:
                    matriz_raw = frame_crop
                else:
                    matriz_raw = cv2.cvtColor(frame_crop, cv2.COLOR_BGR2GRAY)

                matriz_8bit = normalizar_16bit_para_8bit(matriz_raw)

                # Gira 90 graus no sentido horário
                matriz_8bit = cv2.rotate(matriz_8bit, cv2.ROTATE_90_CLOCKWISE)
                h_orig, w_orig = matriz_8bit.shape[:2]

                # Upscaling 3x mantendo a nova proporção vertical (576 x 768 px)
                escala = 3
                w_hd, h_hd = w_orig * escala, h_orig * escala
                frame_hd = cv2.resize(matriz_8bit, (w_hd, h_hd), interpolation=cv2.INTER_CUBIC)
                frame_colorido = cv2.applyColorMap(frame_hd, cv2.COLORMAP_INFERNO)

                # Estatísticas e detecção de hotspot na matriz já rotacionada
                mu_global = float(np.mean(matriz_8bit))
                sigma_global = float(np.std(matriz_8bit))
                _, _, _, max_loc = cv2.minMaxLoc(matriz_8bit)
                x_orig, y_orig = max_loc

                y_min, y_max = max(0, y_orig - 2), min(h_orig, y_orig + 2)
                x_min, x_max = max(0, x_orig - 2), min(w_orig, x_orig + 2)
                mu_local = float(np.mean(matriz_8bit[y_min:y_max, x_min:x_max]))
                is_anomalia = mu_local > (mu_global + (config.K_THRESHOLD * sigma_global))

                # Marcações e texto nítidos em alta definição
                x_hd, y_hd = x_orig * escala, y_orig * escala
                cv2.rectangle(frame_colorido, (max(0, x_hd - 30), max(0, y_hd - 30)),
                              (min(w_hd, x_hd + 30), min(h_hd, y_hd + 30)), (255, 255, 255), 2)
                cv2.drawMarker(frame_colorido, (x_hd, y_hd), (0, 255, 0), cv2.MARKER_CROSS, 16, 2)

                if is_anomalia:
                    cv2.putText(frame_colorido, "! HOTSPOT DETECTADO !", (20, 40),
                                cv2.FONT_HERSHEY_SIMPLEX, 0.75, (0, 0, 255), 2, cv2.LINE_AA)

                ok, buffer = cv2.imencode(".jpg", frame_colorido, [int(cv2.IMWRITE_JPEG_QUALITY), 70])
                if ok:
                    with lock_termico:
                        frame_termico_global = buffer.tobytes()
                        ultimo_frame_termico = time.monotonic()
                        status_termico["anomalia"] = bool(is_anomalia)
                        status_termico["local"] = mu_local
                        status_termico["global"] = mu_global

                decorrido = time.time() - inicio
                if decorrido < 0.066:
                    time.sleep(0.066 - decorrido)
        finally:
            cap.release()
            with lock_termico:
                frame_termico_global = None
        time.sleep(1)


# Thread iniciada com .start()
thread_cam = threading.Thread(target=loop_camera_termica, daemon=True)
thread_cam.start()


def gerar_frames_termicos():
    ultimo_frame = None
    ultimo_novo = time.monotonic()
    while True:
        with lock_termico:
            frame = frame_termico_global
        if frame is None or frame is ultimo_frame:
            if time.monotonic() - ultimo_novo > 5:
                return
            time.sleep(0.03)
            continue
        ultimo_frame = frame
        ultimo_novo = time.monotonic()
        yield (
            b"--frame\r\n"
            b"Content-Type: image/jpeg\r\n"
            b"Content-Length: "
            + str(len(frame)).encode()
            + b"\r\n\r\n"
            + frame
            + b"\r\n"
        )


def get_thermal_status():
    with lock_termico:
        dados = dict(status_termico)
        ativo = (
            frame_termico_global is not None
            and (time.monotonic() - ultimo_frame_termico) <= config.CAMERA_TIMEOUT_S
        )
    dados["ativo"] = ativo
    return dados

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
    "min": 0.0,
    "max": 0.0,
    "radiometrico": False,
    "unidade": "rel.",
    "resolucao": "",
    "estado": "desconectada",
}
ultimo_frame_termico = 0.0
_cache_placeholders = {}


def criar_frame_placeholder(texto, subtexto=""):
    """Gera um JPEG de status na mesma orientação do vídeo para manter o MJPEG ativo."""
    chave = (texto, subtexto, getattr(config, "CAMERA_ROTATE", 90))
    if chave in _cache_placeholders:
        return _cache_placeholders[chave]

    graus = getattr(config, "CAMERA_ROTATE", 90)
    larg, alt = (576, 768) if graus in (90, 270) else (768, 576)

    img = np.full((alt, larg, 3), (18, 22, 30), dtype=np.uint8)
    cv2.rectangle(img, (16, 16), (larg - 16, alt - 16), (55, 70, 95), 2)

    fonte = cv2.FONT_HERSHEY_SIMPLEX
    escala_p = 0.8
    esp_p = 2
    (tw, th), _ = cv2.getTextSize(texto, fonte, escala_p, esp_p)
    x_txt = max(20, (larg - tw) // 2)
    y_txt = alt // 2
    cv2.putText(
        img, texto, (x_txt, y_txt), fonte, escala_p, (0, 190, 255), esp_p, cv2.LINE_AA
    )

    if subtexto:
        (sw, _), _ = cv2.getTextSize(subtexto, fonte, 0.55, 1)
        x_sub = max(20, (larg - sw) // 2)
        cv2.putText(
            img,
            subtexto,
            (x_sub, y_txt + 36),
            fonte,
            0.55,
            (160, 175, 195),
            1,
            cv2.LINE_AA,
        )

    ok, buf = cv2.imencode(".jpg", img, [int(cv2.IMWRITE_JPEG_QUALITY), 70])
    frame_bytes = buf.tobytes() if ok else b""
    _cache_placeholders[chave] = frame_bytes
    return frame_bytes


def normalizar_para_8bit(matriz):
    """Normaliza matriz 16-bit ou 8-bit com limpeza de NaN, recorte por percentis (1%-99%) e CLAHE."""
    dados = matriz.astype(np.float32)
    if np.isnan(dados).any():
        mediana = float(np.nanmedian(dados))
        dados = np.nan_to_num(dados, nan=0.0 if np.isnan(mediana) else mediana)

    v_min = float(np.percentile(dados, 1))
    v_max = float(np.percentile(dados, 99))
    if v_max - v_min < 1e-3:
        v_min = float(np.min(dados))
        v_max = float(np.max(dados))

    if v_max - v_min < 1e-3:
        img_8bit = np.zeros(dados.shape, dtype=np.uint8)
    else:
        clipped = np.clip(dados, v_min, v_max)
        img_8bit = cv2.normalize(clipped, None, 0, 255, cv2.NORM_MINMAX, cv2.CV_8U)

    clahe = cv2.createCLAHE(clipLimit=2.0, tileGridSize=(8, 8))
    return clahe.apply(img_8bit)


def aplicar_rotacao(matriz, graus):
    if graus == 90:
        return cv2.rotate(matriz, cv2.ROTATE_90_CLOCKWISE)
    if graus == 180:
        return cv2.rotate(matriz, cv2.ROTATE_180)
    if graus == 270:
        return cv2.rotate(matriz, cv2.ROTATE_90_COUNTERCLOCKWISE)
    return matriz


def extrair_dados_termicos(frame_raw):
    """
    Separa o quadro composto 256x384 (YUYV bruto) sem cortes indevidos:
    - Metade superior (0:192): imagem visual
    - Metade inferior (192:384): matriz radiométrica 16-bit convertida para °C
    Retorna: (matriz_visual, matriz_temp_c_ou_None)
    """
    # Stream bruto YUYV composto 256x384 (shape (384, 256, 2) ou achatado (1, 196608))
    if frame_raw.dtype == np.uint8 and frame_raw.size == 384 * 256 * 2:
        raw_2d = frame_raw.reshape((384, 256, 2))
        visual_y = raw_2d[0:192, :, 0]
        th_bytes = raw_2d[192:384, :, :]
        raw_u16 = (th_bytes[:, :, 1].astype(np.uint16) << 8) | th_bytes[:, :, 0].astype(
            np.uint16
        )
        temp_c = (raw_u16.astype(np.float32) / 64.0) - 273.15

        media_c = float(np.mean(temp_c))
        if -20.0 <= media_c <= 200.0:
            return raw_u16, temp_c
        return visual_y, None

    # Stream bruto YUYV simples 256x192
    if frame_raw.dtype == np.uint8 and frame_raw.size == 192 * 256 * 2:
        raw_2d = frame_raw.reshape((192, 256, 2))
        return raw_2d[:, :, 0], None

    # Fallback: stream já convertido para BGR ou escala de cinza pelo OpenCV
    alt_raw, larg_raw = frame_raw.shape[:2]
    frame_crop = (
        frame_raw[0:192, 0:256] if (alt_raw == 384 and larg_raw == 256) else frame_raw
    )

    if frame_crop.dtype == np.uint16 or frame_crop.ndim == 2:
        return frame_crop, None
    return cv2.cvtColor(frame_crop, cv2.COLOR_BGR2GRAY), None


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

    largura_req = int(getattr(config, "CAMERA_WIDTH", 256))
    altura_req = int(getattr(config, "CAMERA_HEIGHT", 384))
    max_falhas = int(getattr(config, "CAMERA_MAX_FAILS", 8))

    while True:
        fonte = localizar_camera_termica()
        if fonte is None:
            _termico_set_estado("desconectada")
            with lock_termico:
                frame_termico_global = None
            time.sleep(1.5)
            continue

        _termico_set_estado("abrindo")
        cap = cv2.VideoCapture(fonte, cv2.CAP_V4L2)
        try:
            if not cap.isOpened():
                time.sleep(1.5)
                continue

            # Negociação explícita inspirada no video_stream.py para manter consistência ao reabrir
            cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
            cap.set(cv2.CAP_PROP_FOURCC, cv2.VideoWriter_fourcc(*"YUYV"))
            cap.set(cv2.CAP_PROP_FRAME_WIDTH, largura_req)
            cap.set(cv2.CAP_PROP_FRAME_HEIGHT, altura_req)
            cap.set(cv2.CAP_PROP_CONVERT_RGB, 0.0)

            ret, frame_teste = cap.read()

            # Fallback seguro caso o driver não entregue YUYV bruto esperado
            buffer_invalido = (
                not ret
                or frame_teste is None
                or (
                    frame_teste.ndim == 2
                    and frame_teste.shape[0] == 1
                    and frame_teste.size not in (384 * 256 * 2, 192 * 256 * 2)
                )
            )
            if buffer_invalido:
                cap.set(cv2.CAP_PROP_CONVERT_RGB, 1.0)
                ret, frame_teste = cap.read()
                if not ret or frame_teste is None:
                    time.sleep(1.5)
                    continue

            graus = int(getattr(config, "CAMERA_ROTATE", 90))
            vis_teste, temp_teste = extrair_dados_termicos(frame_teste)
            vis_teste = aplicar_rotacao(vis_teste, graus)
            h_t, w_t = vis_teste.shape[:2]
            print(
                f"[CÂMERA] Aberta em {fonte} | raw={frame_teste.shape} ({frame_teste.dtype}) "
                f"| exibição={w_t}x{h_t} | radiométrico (°C)={temp_teste is not None}"
            )

            _termico_set_estado("ativa")
            falhas = 0

            while True:
                inicio = time.time()
                ret, frame_raw = cap.read()
                if not ret or frame_raw is None:
                    falhas += 1
                    if falhas >= max_falhas:
                        print(
                            f"[CÂMERA] {falhas} falhas consecutivas; liberando e reabrindo dispositivo..."
                        )
                        break
                    time.sleep(0.05)
                    continue
                falhas = 0

                matriz_vis, matriz_temp_c = extrair_dados_termicos(frame_raw)

                graus = int(getattr(config, "CAMERA_ROTATE", 90))
                matriz_vis = aplicar_rotacao(matriz_vis, graus)
                if matriz_temp_c is not None:
                    matriz_temp_c = aplicar_rotacao(matriz_temp_c, graus)

                matriz_8bit = normalizar_para_8bit(matriz_vis)
                h_orig, w_orig = matriz_8bit.shape[:2]

                # Upscaling proporcional (3x -> 576x768) para overlays e textos nítidos
                escala = 3 if max(h_orig, w_orig) <= 320 else 1
                w_hd, h_hd = w_orig * escala, h_orig * escala
                frame_hd = (
                    cv2.resize(matriz_8bit, (w_hd, h_hd), interpolation=cv2.INTER_CUBIC)
                    if escala > 1
                    else matriz_8bit
                )
                frame_colorido = cv2.applyColorMap(frame_hd, cv2.COLORMAP_INFERNO)

                # Estatísticas em °C reais (se disponível) ou na matriz pré-CLAHE
                radiometrico = matriz_temp_c is not None
                base_calc = (
                    matriz_temp_c if radiometrico else matriz_vis.astype(np.float32)
                )

                mu_global = float(np.mean(base_calc))
                sigma_global = float(np.std(base_calc))
                v_min, v_max, _, max_loc = cv2.minMaxLoc(base_calc)
                x_orig, y_orig = max_loc

                y_min, y_max = max(0, y_orig - 2), min(h_orig, y_orig + 2)
                x_min, x_max = max(0, x_orig - 2), min(w_orig, x_orig + 2)
                mu_local = float(np.mean(base_calc[y_min:y_max, x_min:x_max]))

                if radiometrico:
                    delta_min = float(getattr(config, "THERMAL_MIN_DELTA_C", 4.0))
                    is_anomalia = (
                        mu_local > (mu_global + config.K_THRESHOLD * sigma_global)
                        and (mu_local - mu_global) >= delta_min
                    )
                else:
                    is_anomalia = mu_local > (
                        mu_global + config.K_THRESHOLD * sigma_global
                    )

                # Mira no ponto mais quente
                x_hd, y_hd = x_orig * escala, y_orig * escala
                cv2.rectangle(
                    frame_colorido,
                    (max(0, x_hd - 24), max(0, y_hd - 24)),
                    (min(w_hd - 1, x_hd + 24), min(h_hd - 1, y_hd + 24)),
                    (255, 255, 255),
                    2,
                )
                cv2.drawMarker(
                    frame_colorido, (x_hd, y_hd), (0, 255, 0), cv2.MARKER_CROSS, 14, 2
                )

                if radiometrico:
                    rotulo = f"{mu_local:.1f} C"
                    tx = min(max(8, x_hd + 28), max(8, w_hd - 110))
                    ty = min(max(24, y_hd + 6), h_hd - 10)
                    cv2.putText(
                        frame_colorido,
                        rotulo,
                        (tx, ty),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.6,
                        (0, 0, 0),
                        3,
                        cv2.LINE_AA,
                    )
                    cv2.putText(
                        frame_colorido,
                        rotulo,
                        (tx, ty),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.6,
                        (255, 255, 255),
                        1,
                        cv2.LINE_AA,
                    )

                if is_anomalia:
                    cv2.putText(
                        frame_colorido,
                        "! HOTSPOT !",
                        (16, 34),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.75,
                        (0, 0, 255),
                        2,
                        cv2.LINE_AA,
                    )

                ok, buffer = cv2.imencode(
                    ".jpg", frame_colorido, [int(cv2.IMWRITE_JPEG_QUALITY), 70]
                )
                if ok:
                    with lock_termico:
                        frame_termico_global = buffer.tobytes()
                        ultimo_frame_termico = time.monotonic()
                        status_termico["anomalia"] = bool(is_anomalia)
                        status_termico["local"] = round(mu_local, 1)
                        status_termico["global"] = round(mu_global, 1)
                        status_termico["min"] = round(float(v_min), 1)
                        status_termico["max"] = round(float(v_max), 1)
                        status_termico["radiometrico"] = radiometrico
                        status_termico["unidade"] = "°C" if radiometrico else "rel."
                        status_termico["resolucao"] = f"{w_orig}x{h_orig}"

                decorrido = time.time() - inicio
                if decorrido < 0.066:
                    time.sleep(0.066 - decorrido)
        finally:
            cap.release()
            with lock_termico:
                frame_termico_global = None
        time.sleep(0.5)


thread_cam = threading.Thread(target=loop_camera_termica, daemon=True)
thread_cam.start()


def _montar_chunk_mjpeg(frame_bytes):
    return (
        b"--frame\r\n"
        b"Content-Type: image/jpeg\r\n"
        b"Content-Length: "
        + str(len(frame_bytes)).encode()
        + b"\r\n\r\n"
        + frame_bytes
        + b"\r\n"
    )


def gerar_frames_termicos():
    """
    Mantém o stream HTTP MJPEG continuamente aberto.
    Quando a câmera pausa ou reconecta, entrega um frame placeholder em vez de encerrar o stream.
    """
    ultimo_frame = None
    ultimo_placeholder_ts = 0.0
    timeout_s = float(getattr(config, "CAMERA_TIMEOUT_S", 5.0))

    while True:
        with lock_termico:
            frame = frame_termico_global
            estado = status_termico.get("estado", "desconectada")
            idade = time.monotonic() - ultimo_frame_termico

        if frame is not None and idade <= timeout_s:
            if frame is not ultimo_frame:
                ultimo_frame = frame
                yield _montar_chunk_mjpeg(frame)
            else:
                time.sleep(0.03)
            continue

        # Câmera indisponível ou reiniciando: mantém conexão viva com placeholder a ~2 Hz
        agora = time.monotonic()
        if agora - ultimo_placeholder_ts >= 0.5:
            ultimo_placeholder_ts = agora
            ultimo_frame = None
            if estado == "abrindo":
                ph = criar_frame_placeholder(
                    "RECONECTANDO CAMERA...", "Aguardando driver V4L2"
                )
            elif estado == "ativa":
                ph = criar_frame_placeholder(
                    "SINAL INTERROMPIDO", "Tentando retomar captura..."
                )
            else:
                ph = criar_frame_placeholder(
                    "CAMERA DESCONECTADA", "Verifique cabo/porta USB"
                )
            if ph:
                yield _montar_chunk_mjpeg(ph)
        time.sleep(0.1)


def get_thermal_status():
    timeout_s = float(getattr(config, "CAMERA_TIMEOUT_S", 5.0))
    with lock_termico:
        dados = dict(status_termico)
        ativo = (
            frame_termico_global is not None
            and (time.monotonic() - ultimo_frame_termico) <= timeout_s
        )
    dados["ativo"] = ativo
    return dados

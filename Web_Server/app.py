import sys
import signal
import threading
from flask import Flask, jsonify, render_template, request, Response, redirect

import modules.system_telemetry as sys_tel
import modules.thermal_camera as thermal
import modules.esp32_telemetry as esp32
import modules.lidar_supervisor as lidar
import modules.network_manager as net

app = Flask(__name__)


@app.route("/")
def index():
    return render_template("index.html")


@app.route("/api/stats")
def stats():
    return jsonify(
        {
            "cores": sys_tel.ler_uso_cores(),
            "temperatura": sys_tel.ler_temperatura_cpu(),
            "rpm": sys_tel.ler_rpm_cooler(),
        }
    )


@app.route("/api/esp32")
def api_esp32():
    return jsonify(esp32.get_esp32_status())


@app.route("/lidar_map.jpg")
def lidar_map():
    frame, status_code = lidar.get_lidar_frame()
    if frame is None:
        return Response("LiDAR indisponível", status=status_code)
    resp = Response(frame, mimetype="image/jpeg")
    resp.headers["Cache-Control"] = "no-cache, no-store, must-revalidate"
    return resp


@app.route("/thermal_feed")
def thermal_feed():
    resp = Response(
        thermal.gerar_frames_termicos(),
        mimetype="multipart/x-mixed-replace; boundary=frame",
    )
    resp.headers["Cache-Control"] = "no-cache, no-store, must-revalidate"
    return resp


@app.route("/api/lidar_status")
def api_lidar_status():
    return jsonify(lidar.get_lidar_status())


@app.route("/api/thermal_status")
def thermal_status():
    return jsonify(thermal.get_thermal_status())


@app.route("/api/wifi/config", methods=["GET"])
def wifi_config_get():
    return jsonify(net.get_wifi_status())


@app.route("/api/wifi/config", methods=["POST"])
def wifi_config_set():
    dados = request.get_json(silent=True) or {}
    modo = dados.get("mode")
    if modo not in ("ap", "client"):
        return jsonify({"status": "error", "message": "Modo inválido."}), 400

    if net.estado_wifi["aplicando"]:
        return (
            jsonify({"status": "error", "message": "Troca de rede em andamento."}),
            409,
        )

    cfg = net.carregar_config_wifi()
    cfg["mode"] = modo
    if modo == "client":
        ssid = str(dados.get("ssid") or cfg["ssid"]).strip()
        senha = str(dados.get("password") or "")
        if not ssid:
            return jsonify({"status": "error", "message": "SSID obrigatório."}), 400
        if senha and not (8 <= len(senha) <= 63):
            return (
                jsonify(
                    {
                        "status": "error",
                        "message": "Senha deve ter entre 8 e 63 caracteres.",
                    }
                ),
                400,
            )
        elif ssid == cfg["ssid"] and not senha:
            senha = cfg["password"]
        cfg["ssid"], cfg["password"] = ssid, senha

    try:
        net.salvar_config_wifi(cfg)
    except Exception as e:
        return (
            jsonify(
                {"status": "error", "message": f"Falha ao salvar configuração: {e}"}
            ),
            500,
        )

    threading.Thread(target=net.aplicar_com_atraso, args=(cfg,), daemon=True).start()
    msg = f"Modo {modo} configurado. Conectando..."
    return jsonify({"status": "processing", "message": msg})


@app.route("/hotspot-detect.html")
@app.route("/generate_204")
@app.route("/gen_204")
@app.route("/ncsi.txt")
@app.route("/connecttest.txt")
def captive_portal():
    return redirect("http://10.42.0.1/", code=302)


if __name__ == "__main__":

    def _ao_receber_sigterm(signum, frame):
        lidar.parar_processo_lidar()
        sys.exit(0)

    signal.signal(signal.SIGTERM, _ao_receber_sigterm)
    threading.Thread(target=net.aplicar_ao_iniciar, daemon=True).start()
    app.run(host="0.0.0.0", port=80, debug=False, threaded=True)

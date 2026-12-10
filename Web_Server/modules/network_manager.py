import json
import os
import tempfile
import threading
import time
import subprocess
import config

lock_wifi_arquivo = threading.Lock()
lock_wifi_aplicacao = threading.Lock()
estado_wifi = {"aplicando": False, "ultimo_erro": ""}


def carregar_config_wifi():
    cfg = dict(config.WIFI_DEFAULT)
    with lock_wifi_arquivo:
        try:
            with open(config.WIFI_CONFIG_FILE, "r", encoding="utf-8") as f:
                dados = json.load(f)
            if isinstance(dados, dict):
                cfg["mode"] = dados.get("mode", "ap")
                cfg["ssid"] = str(dados.get("ssid", "") or "")
                cfg["password"] = str(dados.get("password", "") or "")
        except FileNotFoundError:
            pass
        except (ValueError, OSError):
            pass
    if cfg["mode"] not in ("ap", "client"):
        cfg["mode"] = "ap"
    return cfg


def salvar_config_wifi(cfg):
    dados = {k: cfg.get(k, config.WIFI_DEFAULT[k]) for k in config.WIFI_DEFAULT}
    pasta = os.path.dirname(config.WIFI_CONFIG_FILE) or "."
    with lock_wifi_arquivo:
        fd, tmp = tempfile.mkstemp(dir=pasta, prefix=".wifi_cfg_", suffix=".tmp")
        try:
            with os.fdopen(fd, "w", encoding="utf-8") as f:
                json.dump(dados, f, indent=2, ensure_ascii=False)
                f.flush()
                os.fsync(f.fileno())
            os.chmod(tmp, 0o600)
            os.replace(tmp, config.WIFI_CONFIG_FILE)
        except Exception:
            try:
                os.remove(tmp)
            except OSError:
                pass
            raise


def conexoes_ativas():
    ok, out, _ = executar_comando(
        ["nmcli", "-t", "-f", "NAME,DEVICE", "connection", "show", "--active"]
    )
    ativas = {}
    if ok:
        for linha in out.splitlines():
            nome, _, dev = linha.rpartition(":")
            ativas[nome] = dev
    return ativas


def definir_autoconnect(perfil, ligado):
    executar_comando(
        [
            "nmcli",
            "connection",
            "modify",
            perfil,
            "connection.autoconnect",
            "yes" if ligado else "no",
        ]
    )


def ativar_hotspot(persistente=True):
    if persistente:
        definir_autoconnect(config.CLIENT_PROFILE, False)
        definir_autoconnect(config.HOTSPOT_PROFILE, True)
    ok, _, err = executar_comando(
        ["nmcli", "connection", "up", config.HOTSPOT_PROFILE], timeout=20
    )
    return ok, ("" if ok else (err.strip() or "Falha ao ativar o Hotspot."))


def ativar_cliente(ssid, password):
    if not ssid:
        return False, "SSID não configurado."
    definir_autoconnect(config.HOTSPOT_PROFILE, False)
    executar_comando(["nmcli", "connection", "delete", config.CLIENT_PROFILE])

    if config.HOTSPOT_PROFILE in conexoes_ativas():
        executar_comando(["nmcli", "connection", "down", config.HOTSPOT_PROFILE])
        time.sleep(3)

    executar_comando(["nmcli", "device", "wifi", "rescan"])
    time.sleep(3)

    cmd = ["nmcli", "device", "wifi", "connect", ssid, "name", config.CLIENT_PROFILE]
    if password:
        cmd.extend(["password", password])

    ok, out, err = executar_comando(cmd, timeout=30)
    if ok:
        definir_autoconnect(config.CLIENT_PROFILE, True)
        return True, ""
    return False, err.strip() or "Falha ao conectar."


def aplicar_config_wifi(cfg, no_boot=False):
    with lock_wifi_aplicacao:
        estado_wifi["aplicando"] = True
        try:
            ativas = conexoes_ativas()
            if cfg["mode"] == "ap":
                if no_boot and config.HOTSPOT_PROFILE in ativas:
                    definir_autoconnect(config.CLIENT_PROFILE, False)
                    definir_autoconnect(config.HOTSPOT_PROFILE, True)
                    ok, erro = True, ""
                else:
                    ok, erro = ativar_hotspot()
            else:
                if no_boot and config.CLIENT_PROFILE in ativas:
                    definir_autoconnect(config.HOTSPOT_PROFILE, False)
                    ok, erro = True, ""
                else:
                    ok, erro = ativar_cliente(cfg["ssid"], cfg["password"])
                    if not ok:
                        time.sleep(2)
                        ativar_hotspot(persistente=False)
            estado_wifi["ultimo_erro"] = "" if ok else erro
        finally:
            estado_wifi["aplicando"] = False


def aplicar_com_atraso(cfg):
    time.sleep(1.5)
    aplicar_config_wifi(cfg)


def aplicar_ao_iniciar():
    if not os.path.exists(config.WIFI_CONFIG_FILE):
        salvar_config_wifi(config.WIFI_DEFAULT)
    time.sleep(5)
    aplicar_config_wifi(carregar_config_wifi(), no_boot=True)


def executar_comando(cmd_list, timeout=15):
    try:
        res = subprocess.run(
            cmd_list,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=timeout,
        )
        return res.returncode == 0, res.stdout, res.stderr
    except Exception as e:
        return False, "", str(e)

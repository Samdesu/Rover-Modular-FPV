import os

# Wi-Fi
HOTSPOT_PROFILE = "Rover_AP"
CLIENT_PROFILE = "Rover_Client"
WIFI_CONFIG_FILE = os.environ.get(
    "ROVER_WIFI_CONFIG",
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "wifi_config.json"),
)
WIFI_DEFAULT = {"mode": "ap", "ssid": "", "password": ""}

# Câmera Térmica
CAMERA_SOURCE = os.environ.get("ROVER_THERMAL_DEVICE", "/dev/rover_thermal")
CAMERA_NAME_MATCH = os.environ.get("ROVER_THERMAL_NAME", "")
CAMERA_TIMEOUT_S = 2.0
K_THRESHOLD = 3.0

# ESP32
ESP32_PORT = os.environ.get("ROVER_ESP32_PORT", "/dev/rover_esp32")
ESP32_BAUD = int(os.environ.get("ROVER_ESP32_BAUD", "115200"))
ESP32_TIMEOUT_S = 2.0

# LiDAR
LIDAR_MAP_PATH = os.environ.get("ROVER_LIDAR_MAP", "/dev/shm/lidar_map.jpg")
LIDAR_TIMEOUT_S = 2.0
LIDAR_BIN = os.environ.get(
    "ROVER_LIDAR_BIN", "/home/ifbpi/ldlidar_ws/ldlidar_stl_sdk/lidar_generator"
)
LIDAR_PORT = os.environ.get("ROVER_LIDAR_PORT", "/dev/rover_lidar")

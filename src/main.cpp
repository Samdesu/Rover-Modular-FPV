#include <Arduino.h>
#include "./include/boards/hw_v1.h"
#include "./include/Encoder.h"
#include "./include/LocomotionDriver.h"
#include "./include/RadioELRS.h"
#include "./include/GPS.h"
#include "./include/GasSensor.h"
#include "./include/MissionController.h"

using namespace HardwareConfig;

// Instâncias de Hardware Serial
HardwareSerial elrsSerial(1);
HardwareSerial gpsSerial(2);

// Instâncias de Módulos
RoverEncoder enc1(ENC_M1_A, ENC_M1_B);
RoverEncoder enc2(ENC_M2_A, ENC_M2_B);
RoverEncoder enc3(ENC_M3_A, ENC_M3_B);
RoverEncoder enc4(ENC_M4_A, ENC_M4_B);

LocomotionDriver chassis(enc1, enc2, enc3, enc4);
RoverRadio radio(elrsSerial, ELRS_RX_PIN, ELRS_TX_PIN);
RoverGPS gps(gpsSerial, GPS_RX_PIN, GPS_TX_PIN, 9600);
GasSensorManager gases(I2C_SDA_PIN, I2C_SCL_PIN);

// Supervisor de Estado
MissionController supervisor(radio, chassis);

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 1500) { delay(10); }
    Serial.println("=== ROVER BASE CONTROLLER (CLEAN ARCHITECTURE) ===");

    enc1.begin();
    enc2.begin();
    enc3.begin();
    enc4.begin();

    chassis.begin();
    radio.begin();
    gps.begin();
    gases.begin();

    Serial.println("Subsistemas inicializados com sucesso.");
}

void loop() {
    // 1. Atualizações assíncronas de entrada
    radio.update();
    gps.update();
    gases.update();

    // 2. Tomada de decisão e chaveamento de controle
    supervisor.update();

    // 3. Aplicação do trem de tração
    chassis.update();

    // Telemetria periódica no Monitor Serial (1 Hz)
    static unsigned long lastLog = 0;
    if (millis() - lastLog >= 1000) {
        lastLog = millis();
        const char* modoStr = (supervisor.getCurrentMode() == OperationMode::MANUAL_TELEOP) ? "MANUAL" :
                              (supervisor.getCurrentMode() == OperationMode::AUTONOMOUS_MISSION) ? "MISSAO" : "FAILSAFE";

        Serial.printf("[STATUS] Modo: %s | Link ELRS: %d | Sats GPS: %d\n", 
                      modoStr, radio.isConnected(), gps.getSatellites());
    }

    vTaskDelay(pdMS_TO_TICKS(2));
}
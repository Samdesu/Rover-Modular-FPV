#include <Arduino.h>
#include <Wire.h>
#include "boards/hw_v1.h"
#include "Encoder.h"
#include "LocomotionDriver.h"
#include "RadioELRS.h"
#include "GPS.h"
#include "GasSensor.h"
#include "MissionController.h"
#include "TelemetryManager.h"

using namespace RoverHardware;

// ==============================================================================
// MODO DA PORTA SERIAL USB:
//   0 = Produção (envia SOMENTE JSON limpo a 10 Hz para a Raspberry Pi)
//   1 = Bancada  (desativa JSON e exibe painel legível + scanner I2C a 2 Hz)
// ==============================================================================
#define MODO_DEBUG_SERIAL 0

// Portas UART físicas
HardwareSerial elrsSerial(1);
HardwareSerial gpsSerial(2);

// Subsistemas de hardware
RoverEncoder enc1(PINA_M1, PINB_M1, 90.0);
RoverEncoder enc2(PINA_M2, PINB_M2, 90.0);
RoverEncoder enc3(PINA_M3, PINB_M3, 90.0);
RoverEncoder enc4(PINA_M4, PINB_M4, 90.0);

LocomotionDriver chassis(enc1, enc2, enc3, enc4);
RadioELRS radio(elrsSerial, ELRS_RX_PIN, ELRS_TX_PIN);
GPS gps(gpsSerial, GPS_RX_PIN, GPS_TX_PIN, 9600);
GasSensorManager gases(I2C_SDA_PIN, I2C_SCL_PIN);

// Supervisor de Missão e Telemetria NDJSON (10 Hz / 100 ms via USB)
MissionController supervisor(radio, chassis);
TelemetryManager telemetry(Serial, radio, supervisor, chassis,
                           enc1, enc2, enc3, enc4, gps, gases, 100);

#if MODO_DEBUG_SERIAL
unsigned long tempoUltimoDebug = 0;
constexpr unsigned long INTERVALO_DEBUG_MS = 500;

void escanearBarramentoI2C();
void imprimirDiagnosticoCompleto();
#endif

void setup() {
    Serial.begin(115200);
    unsigned long startSerial = millis();
    while (!Serial && (millis() - startSerial < 1500)) {
        delay(10);
    }

    enc1.begin();
    enc2.begin();
    enc3.begin();
    enc4.begin();
    chassis.begin();
    radio.begin();
    gps.begin();

    // Timeout de 50 ms e clock de 50 kHz para estabilidade no conversor lógico I2C
    bool gasOk = gases.begin(50, 50000);
    telemetry.begin();

#if MODO_DEBUG_SERIAL
    Serial.println("\n=======================================================");
    Serial.println("         ROVER MECANUM - DIAGNÓSTICO DE BANCADA        ");
    Serial.println("=======================================================");
    Serial.println("[OK] Encoders, Drivers, ELRS e GPS inicializados.");
    Serial.println(gasOk ? "[OK] ADS1115 (Gases) conectado a 50 kHz."
                         : "[AVISO] Nenhum ADS1115 detectado no boot.");
    escanearBarramentoI2C();
#else
    (void)gasOk;
#endif
}

void loop() {
    // 1. Atualização dos periféricos de entrada
    radio.update();
    gps.update();
    gases.update();
    enc1.update();
    enc2.update();
    enc3.update();
    enc4.update();

    // 2. Máquina de estados e controle dos motores
    supervisor.update();
    chassis.update();

    // 3. Comunicação USB (JSON exclusivo em produção OU painel humano em bancada)
#if MODO_DEBUG_SERIAL
    if (millis() - tempoUltimoDebug >= INTERVALO_DEBUG_MS) {
        tempoUltimoDebug = millis();
        imprimirDiagnosticoCompleto();
    }
#else
    telemetry.update();
#endif

    // Respiro para o escalonador do FreeRTOS
    vTaskDelay(pdMS_TO_TICKS(2));
}

#if MODO_DEBUG_SERIAL
void escanearBarramentoI2C() {
    Serial.printf("[SCAN I2C] Varrendo SDA=%u, SCL=%u...\n", I2C_SDA_PIN, I2C_SCL_PIN);
    int encontrados = 0;

    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        uint8_t error = Wire.endTransmission();

        if (error == 0) {
            Serial.printf("  -> Dispositivo I2C encontrado: 0x%02X\n", addr);
            encontrados++;
        } else if (error == 4) {
            Serial.printf("  -> Erro / linha presa em: 0x%02X\n", addr);
        }
    }

    if (encontrados == 0) {
        Serial.println("  -> Nenhum dispositivo respondeu no barramento I2C.");
    }
    Serial.println("-------------------------------------------------------");
}

void imprimirDiagnosticoCompleto() {
    const char* modoStr = (supervisor.getCurrentMode() == OperationMode::MANUAL_TELEOP)      ? "MANUAL" :
                          (supervisor.getCurrentMode() == OperationMode::AUTONOMOUS_MISSION) ? "MISSAO" : "FAILSAFE_STOP";

    Serial.println("-------------------- [ TELEMETRIA GERAL ] --------------------");
    Serial.printf("[RADIO] Link: %s | Armado(CH5): %s (Raw: %4d) | Modo(CH6): %s (Raw: %4d)\n",
                  radio.isConnected() ? "CONECTADO" : "DESCONECTADO",
                  radio.isArmed() ? "SIM" : "NAO",
                  radio.getChannelRaw(5),
                  modoStr,
                  radio.getChannelRaw(6));

    Serial.printf("[STICKS] X(Roll): %4d | Y(Pitch): %4d | Z(Yaw): %4d\n",
                  radio.getAxisX(), radio.getAxisY(), radio.getAxisZ());

    chassis.printDebug();

    Serial.printf("[ENCODERS] M1: %6lld | M2: %6lld | M3: %6lld | M4: %6lld\n",
                  (long long)enc1.getCount(),
                  (long long)enc2.getCount(),
                  (long long)enc3.getCount(),
                  (long long)enc4.getCount());

    if (gps.hasFix()) {
        Serial.printf("[GPS] Fix: SIM | Sats: %2u | Lat: %.6f | Lng: %.6f | Vel: %.1f km/h\n",
                      gps.getSatellites(), gps.getLatitude(), gps.getLongitude(), gps.getSpeedKmh());
    } else {
        Serial.printf("[GPS] Fix: BUSCANDO | Sats: %2u\n", gps.getSatellites());
    }

    gases.printDiagnostics(Serial);

    Serial.printf("[GASES 0x48] %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm)\n",
                  gases.getSensorName(0), gases.getVoltage(0), gases.getPPM(0),
                  gases.getSensorName(1), gases.getVoltage(1), gases.getPPM(1),
                  gases.getSensorName(2), gases.getVoltage(2), gases.getPPM(2),
                  gases.getSensorName(3), gases.getVoltage(3), gases.getPPM(3));

    Serial.printf("[GASES 0x49] %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm)\n",
                  gases.getSensorName(4), gases.getVoltage(4), gases.getPPM(4),
                  gases.getSensorName(5), gases.getVoltage(5), gases.getPPM(5),
                  gases.getSensorName(6), gases.getVoltage(6), gases.getPPM(6),
                  gases.getSensorName(7), gases.getVoltage(7), gases.getPPM(7));
    Serial.println();
}
#endif
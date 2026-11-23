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

// Instâncias de Hardware Serial
HardwareSerial elrsSerial(1);
HardwareSerial gpsSerial(2);

// Instâncias de Módulos (exatamente conforme a base atual do seu projeto)
RoverEncoder enc1(PINA_M1, PINB_M1, 90.0);
RoverEncoder enc2(PINA_M2, PINB_M2, 90.0);
RoverEncoder enc3(PINA_M3, PINB_M3, 90.0);
RoverEncoder enc4(PINA_M4, PINB_M4, 90.0);

LocomotionDriver chassis(enc1, enc2, enc3, enc4);
RadioELRS radio(elrsSerial, ELRS_RX_PIN, ELRS_TX_PIN);
GPS gps(gpsSerial, GPS_RX_PIN, GPS_TX_PIN, 9600);
GasSensorManager gases(I2C_SDA_PIN, I2C_SCL_PIN);

// Supervisor de Missão
MissionController supervisor(radio, chassis);

// Envio de telemetria a 10 Hz (100 ms) via porta Serial USB
TelemetryManager telemetry(Serial, radio, supervisor, chassis, enc1, enc2, enc3, enc4, gps, gases, 100);

// Temporizador de Diagnóstico Serial
unsigned long tempoUltimoDebug = 0;
const unsigned long INTERVALO_DEBUG_MS = 500; // 2x por segundo

void escanearBarramentoI2C();
void imprimirDiagnosticoCompleto();

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 2000) { delay(10); }

    Serial.println("\n=======================================================");
    Serial.println("         ROVER MECANUM - DIAGNÓSTICO DE HARDWARE        ");
    Serial.println("=======================================================");

    // Inicialização dos subsistemas
    enc1.begin();
    enc2.begin();
    enc3.begin();
    enc4.begin();
    Serial.println("[OK] Encoders PCNT configurados.");

    chassis.begin();
    Serial.println("[OK] Drivers XY-160D configurados.");

    radio.begin();
    Serial.println("[OK] Receptor ExpressLRS iniciado.");

    gps.begin();
    Serial.println("[OK] GPS Holybro M10 iniciado.");

    // Inicializa I2C a 50 kHz (50000 Hz) e timeout de 50 ms para aliviar o conversor lógico
    if (gases.begin(50, 50000)) {
        Serial.println("[OK] Matriz ADS1115 (Gases) conectada via I2C a 50 kHz.");
    } else {
        Serial.println("[AVISO] Falha ao detectar um ou mais ADS1115 no I2C.");
    }

    // Faz uma varredura física no barramento para listar endereços ativos no boot
    escanearBarramentoI2C();
    telemetry.begin();
    Serial.println("[OK] Telemetria configurada para envio a 10 Hz via Serial USB.");

    Serial.println("Sistema pronto. Movimente os joysticks e observe o terminal...\n");
}

void loop() {
    // 1. Atualizações dos periféricos de entrada
    radio.update();
    gps.update();
    gases.update();
    enc1.update();
    enc2.update();
    enc3.update();
    enc4.update();

    // 2. Máquina de Estados / Supervisor de Missão
    supervisor.update();

    // 3. Aplicação física do trem de força
    chassis.update();

    // 4. Painel de Diagnóstico Não-Bloqueante
    if (millis() - tempoUltimoDebug >= INTERVALO_DEBUG_MS) {
        tempoUltimoDebug = millis();
        imprimirDiagnosticoCompleto();
    }

    // 5. Envio de Telemetria
    telemetry.update();

    // Respiro essencial para o escalonador do FreeRTOS
    vTaskDelay(pdMS_TO_TICKS(2));
}

void escanearBarramentoI2C() {
    Serial.println("\n--- [ DIAGNOSTICO FISICO DO BARRAMENTO I2C ] ---");
    // 2. Testa especificamente os endereços 0x48 e 0x49 e imprime o código de erro real
    const uint8_t alvos[2] = {0x48, 0x49};
    for (int i = 0; i < 2; i++) {
        Wire.beginTransmission(alvos[i]);
        uint8_t err = Wire.endTransmission();
        Serial.printf("[TESTE 0x%02X] Codigo de retorno Wire: %u -> ", alvos[i], err);
        switch (err) {
            case 0: Serial.println("SUCESSO (Modulo respondeu ACK!)"); break;
            case 2: Serial.println("ERRO 2 (NACK no endereco: Fio SDA/SCL invertido, ADDR errado ou modulo desligado)"); break;
            case 3: Serial.println("ERRO 3 (NACK nos dados)"); break;
            case 4: Serial.println("ERRO 4 (Erro fisico no barramento / Curto SDA-SCL)"); break;
            case 5: Serial.println("ERRO 5 (TIMEOUT: Linha presa em 0V ou conversor logico saturado)"); break;
            default: Serial.println("Erro desconhecido"); break;
        }
    }
    Serial.println("------------------------------------------------\n");
}

void imprimirDiagnosticoCompleto() {
    // --- ESTADO DO RÁDIO ELRS ---
    bool link = radio.isConnected();
    bool armado = radio.isArmed();
    int ch5_val = radio.getChannelRaw(5);
    int ch6_val = radio.getChannelRaw(6);
    int chX = radio.getAxisX();
    int chY = radio.getAxisY();
    int chZ = radio.getAxisZ();

    const char* modoStr = (supervisor.getCurrentMode() == OperationMode::MANUAL_TELEOP) ? "MANUAL" :
                          (supervisor.getCurrentMode() == OperationMode::AUTONOMOUS_MISSION) ? "MISSAO" : "FAILSAFE_STOP";

    Serial.println("-------------------- [ TELEMETRIA GERAL ] --------------------");
    Serial.printf("[RADIO] Link: %s | Armado(CH5): %s (Raw: %4d) | Modo(CH6): %s (Raw: %4d)\n",
                  link ? "CONECTADO" : "DESCONECTADO",
                  armado ? "SIM" : "NAO",
                  ch5_val,
                  modoStr,
                  ch6_val);

    Serial.printf("[STICKS] X(Roll): %4d | Y(Pitch): %4d | Z(Yaw): %4d\n", chX, chY, chZ);

    // --- ESTADO DOS MOTORES ---
    chassis.printDebug();

    // --- ENCODERS ---
    Serial.printf("[ENCODERS] M1: %6lld | M2: %6lld | M3: %6lld | M4: %6lld\n",
                  (long long)enc1.getPosition(),
                  (long long)enc2.getPosition(),
                  (long long)enc3.getPosition(),
                  (long long)enc4.getPosition());

    // --- GPS ---
    if (gps.hasFix()) {
        Serial.printf("[GPS] Fix: SIM | Sats: %2u | Lat: %.6f | Lng: %.6f | Vel: %.1f km/h\n",
                      gps.getSatellites(), gps.getLatitude(), gps.getLongitude(), gps.getSpeedKmh());
    } else {
        Serial.printf("[GPS] Fix: BUSCANDO | Sats: %2u\n", gps.getSatellites());
    }

    // --- DIAGNÓSTICO I2C E MATRIZ COMPLETA DE GASES (8 CANAIS) ---
    gases.printDiagnostics(); // Mostra [DIAG GAS] ADS 0x48: ONLINE/OFFLINE | ADS 0x49: ONLINE/OFFLINE

    // Módulo 1 (0x48): Canais A0 a A3 (Índices 0 a 3)
    Serial.printf("[GASES 0x48] %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm)\n",
                  gases.getSensorName(0), gases.getVoltage(0), gases.getPPM(0),
                  gases.getSensorName(1), gases.getVoltage(1), gases.getPPM(1),
                  gases.getSensorName(2), gases.getVoltage(2), gases.getPPM(2),
                  gases.getSensorName(3), gases.getVoltage(3), gases.getPPM(3));

    // Módulo 2 (0x49): Canais A0 a A3 (Índices 4 a 7 - Final da Matriz)
    Serial.printf("[GASES 0x49] %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm)\n",
                  gases.getSensorName(4), gases.getVoltage(4), gases.getPPM(4),
                  gases.getSensorName(5), gases.getVoltage(5), gases.getPPM(5),
                  gases.getSensorName(6), gases.getVoltage(6), gases.getPPM(6),
                  gases.getSensorName(7), gases.getVoltage(7), gases.getPPM(7));
    // --- GASES (AMOSTRAGEM RESUMIDA) ---
    Serial.printf("[GASES] %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm) | %s: %.2fV (%.1f ppm)\n",
                  gases.getSensorName(0), gases.getVoltage(0), gases.getPPM(0),
                  gases.getSensorName(1), gases.getVoltage(1), gases.getPPM(1),
                  gases.getSensorName(2), gases.getVoltage(2), gases.getPPM(2),
                  gases.getSensorName(3), gases.getVoltage(3), gases.getPPM(3),
                  gases.getSensorName(4), gases.getVoltage(4), gases.getPPM(4),
                  gases.getSensorName(5), gases.getVoltage(5), gases.getPPM(5),
                  gases.getSensorName(6), gases.getVoltage(6), gases.getPPM(6),
                  gases.getSensorName(7), gases.getVoltage(7), gases.getPPM(7),
                  gases.getSensorName(8), gases.getVoltage(8), gases.getPPM(8));
    Serial.println();
}
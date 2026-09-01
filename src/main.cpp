#include <Arduino.h>
#include <ESP32Encoder.h>
#include <AlfredoCRSF.h>
#include <Adafruit_ADS1X15.h>
#include "include/MotorDriver.h"
#include "include/MicroRosManager.h"

// --- MAPEAMENTO DE PINOS (ESP32-S3) ---
// Drivers ZK-BM1 (IN1 a IN8)
#define M1_IN1 4  
#define M1_IN2 5
#define M2_IN1 6  
#define M2_IN2 7
#define M3_IN1 15 
#define M3_IN2 16
#define M4_IN1 17 
#define M4_IN2 18

// Encoders (Hardware PCNT)
#define ENC1_A 8
#define ENC1_B 9
#define ENC2_A 10
#define ENC2_B 11
#define ENC3_A 12
#define ENC3_B 13
#define ENC4_A 14
#define ENC4_B 21

// Receptor ELRS (UART2 / Serial2)
#define ELRS_RX_PIN 47
#define ELRS_TX_PIN 48

// --- OBJETOS GLOBAIS ---
MotorDriver motors(M1_IN1, M1_IN2, M2_IN1, M2_IN2, M3_IN1, M3_IN2, M4_IN1, M4_IN2);
MicroRosManager uRos;
AlfredoCRSF crsf;
HardwareSerial crsfSerial(2);

ESP32Encoder enc1, enc2, enc3, enc4;
Adafruit_ADS1115 ads[4]; // 4 módulos nos endereços 0x48, 0x49, 0x4A, 0x4B

// --- BUFFERS COMPARTILHADOS (THREAD-SAFE) ---
SemaphoreHandle_t syncMutex;
float shared_gas_values[12] = {0.0f};
int32_t shared_encoder_ticks[4] = {0};

// --- TASK CORE 0: COMUNICAÇÃO (micro-ROS & ELRS) ---
void taskComms(void * pvParams) {
    uRos.begin();
    crsfSerial.begin(CRSF_BAUDRATE, SERIAL_8N1, ELRS_RX_PIN, ELRS_TX_PIN);
    crsf.begin(crsfSerial);

    for (;;) {
        uRos.update();
        crsf.update();

        // Envio de Telemetria ao ROS2
        if (uRos.getState() == MicroRosManager::AGENT_CONNECTED) {
            float temp_gas[12];
            int32_t temp_enc[4];

            if (xSemaphoreTake(syncMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
                memcpy(temp_gas, shared_gas_values, sizeof(shared_gas_values));
                memcpy(temp_enc, shared_encoder_ticks, sizeof(shared_encoder_ticks));
                xSemaphoreGive(syncMutex);
                
                uRos.publishSensors(temp_gas, temp_enc);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20)); // 50 Hz
    }
}

// --- TASK CORE 1: CONTROLE DE TRAÇÃO E LEITURA DE SENSORES ---
void taskControlAndSensors(void * pvParams) {
    motors.begin();

    // Inicializa Encoders com PCNT
    ESP32Encoder::useInternalWeakPullResistors = puType::up;
    enc1.attachFullQuad(ENC1_A, ENC1_B);
    enc2.attachFullQuad(ENC2_A, ENC2_B);
    enc3.attachFullQuad(ENC3_A, ENC3_B);
    enc4.attachFullQuad(ENC4_A, ENC4_B);

    // Inicializa 4x ADS1115
    for (int i = 0; i < 4; i++) {
        ads[i].begin(0x48 + i);
    }

    uint32_t lastSensorRead = 0;

    for (;;) {
        // 1. Atualização dos Encoders
        int32_t current_enc[4] = {
            (int32_t)enc1.getCount(),
            (int32_t)enc2.getCount(),
            (int32_t)enc3.getCount(),
            (int32_t)enc4.getCount()
        };

        // 2. Leitura dos 12 Gases (10 Hz)
        if (millis() - lastSensorRead > 100) {
            lastSensorRead = millis();
            float current_gas[12];
            for (int mod = 0; mod < 4; mod++) {
                for (int ch = 0; ch < 3; ch++) { // 3 canais por ADS = 12 canais
                    current_gas[mod * 3 + ch] = ads[mod].computeVolts(ads[mod].readADC_SingleEnded(ch));
                }
            }

            if (xSemaphoreTake(syncMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
                memcpy(shared_gas_values, current_gas, sizeof(current_gas));
                memcpy(shared_encoder_ticks, current_enc, sizeof(current_enc));
                xSemaphoreGive(syncMutex);
            }
        }

        // 3. Lógica de Controle de Tração (Safety Multiplexer)
        int throttle = 0;
        int steering = 0;

        // Se o rádio ELRS estiver conectado e o Switch de Arm estiver ativado (Canal 5)
        if (crsf.isLinkUp() && crsf.getChannel(5) > 1500) {
            // Modo Manual via Rádio Controle (Canais 2 e 1: Pitch e Roll)
            throttle = map(crsf.getChannel(2), 1000, 2000, -255, 255);
            steering = map(crsf.getChannel(1), 1000, 2000, -255, 255);
            
            // Deadband de segurança nos sticks
            if (abs(throttle) < 15) throttle = 0;
            if (abs(steering) < 15) steering = 0;
        } else {
            // Modo ROS 2 (/cmd_vel vindo da Raspberry Pi 5)
            throttle = (int)(MicroRosManager::linear_x * 255.0f);
            steering = (int)(MicroRosManager::angular_z * 255.0f);
        }

        // Cinemática de Acionamento Diferencial/Skid-Steer
        int leftSpeed  = constrain(throttle + steering, -255, 255);
        int rightSpeed = constrain(throttle - steering, -255, 255);

        motors.setSpeeds(leftSpeed, rightSpeed, leftSpeed, rightSpeed);

        vTaskDelay(pdMS_TO_TICKS(10)); // Malha de controle a 100 Hz
    }
}

void setup() {
    Serial.begin(115200);
    syncMutex = xSemaphoreCreateMutex();

    // Criação das Tarefas nos Núcleos Específicos
    xTaskCreatePinnedToCore(taskComms, "CommsTask", 8192, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(taskControlAndSensors, "ControlTask", 8192, NULL, 3, NULL, 1);
}

void loop() {
    vTaskDelete(NULL); // Elimina a task padrão do Arduino
}
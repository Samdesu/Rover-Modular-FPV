#include "GasSensor.h"
#include <math.h>

const GasSensorParams SENSOR_DATABASE[8] = {
    {"MQ-4",  10.0, 10.0, 1012.7, -2.786},
    {"MQ-6",  10.0, 10.0, 1000.5, -2.366},
    {"MQ-3",  10.0, 10.0, 0.3934, -1.504},
    {"MQ-9",  10.0, 10.0, 599.65, -2.244},
    {"MP-2",  10.0, 10.0, 574.25, -2.222},
    {"MQ-5",  10.0, 10.0, 1163.8, -3.874},
    {"MQ-8",  10.0, 10.0, 976.97, -0.688},
    {"MQ-7",  10.0, 10.0, 99.042, -1.518}
};

GasSensorManager::GasSensorManager(uint8_t sdaPin, uint8_t sclPin)
    : sdaPin_(sdaPin), sclPin_(sclPin), lastReadTime_(0) {
    for (int i = 0; i < 2; i++) {
        moduleOnline_[i] = false;
    }
    for (int i = 0; i < 8; i++) {
        voltages_[i] = 0.0f;
        ppms_[i] = 0.0f;
        sensorConnected_[i] = false;
    }
}

bool GasSensorManager::begin(uint32_t timeoutMs) {
    // 1. Inicializa o barramento com os pinos da placa (GPIO 2 e GPIO 1)
    Wire.begin(sdaPin_, sclPin_);
    
    // 2. Timeout de proteção do barramento (evita travamento do core I2C)
    Wire.setTimeOut(timeoutMs);

    const uint8_t addrs[2] = {0x48, 0x49};
    bool aoMenosUmEncontrado = false;

    // 3. Varredura com detecção segura
    for (int i = 0; i < 2; i++) {
        // Testa se o endereço responde no barramento antes de chamar begin()
        Wire.beginTransmission(addrs[i]);
        byte statusI2C = Wire.endTransmission();

        if (statusI2C == 0) {
            if (ads_[i].begin(addrs[i])) {
                ads_[i].setGain(GAIN_TWOTHIRDS); // Leitura até 6.144V para sinais de 5V
                moduleOnline_[i] = true;
                aoMenosUmEncontrado = true;
            } else {
                moduleOnline_[i] = false;
            }
        } else {
            moduleOnline_[i] = false;
        }
    }

    return aoMenosUmEncontrado;
}

void GasSensorManager::update() {
    // Mantém a amostragem a cada 2000 ms (0.5 Hz)
    if (millis() - lastReadTime_ < 2000) return;
    lastReadTime_ = millis();

    int idx = 0;
    for (int mod = 0; mod < 2; mod++) {
        // Se o módulo ADS1115 não respondeu no boot, pula imediatamente
        // Isso impede as mensagens de erro "requestFrom() returned Error -1"
        if (!moduleOnline_[mod]) {
            for (int ch = 0; ch < 4; ch++) {
                voltages_[idx] = 0.0f;
                ppms_[idx] = 0.0f;
                sensorConnected_[idx] = false;
                idx++;
            }
            continue;
        }

        // Módulo online: lê os 4 canais
        for (int ch = 0; ch < 4; ch++) {
            int16_t adc = ads_[mod].readADC_SingleEnded(ch);
            float v = ads_[mod].computeVolts(adc);

            // Condição de validação: Se a tensão for inferior a 0.08V ou o ADC retornar
            // valor negativo, significa canal desconectado/vazio ou ruído de terra
            if (v < TENSAO_MINIMA_SENSOR_PRESENTE || adc <= 0) {
                voltages_[idx] = 0.0f;
                ppms_[idx] = 0.0f;
                sensorConnected_[idx] = false;
            } else {
                sensorConnected_[idx] = true;
                v = constrain(v, 0.08f, 4.95f);
                voltages_[idx] = v;

                // Cálculo de Rs e PPM seguro contra divisão por zero
                float Rs = SENSOR_DATABASE[idx].RL * ((5.0f - v) / v);
                float ratio = Rs / SENSOR_DATABASE[idx].R0;
                
                if (ratio > 0.0f) {
                    ppms_[idx] = SENSOR_DATABASE[idx].a * pow(ratio, SENSOR_DATABASE[idx].b);
                } else {
                    ppms_[idx] = 0.0f;
                }
            }
            idx++;
        }
    }
}

float GasSensorManager::getVoltage(uint8_t index) const { 
    return (index < 8) ? voltages_[index] : 0.0f; 
}

float GasSensorManager::getPPM(uint8_t index) const { 
    return (index < 8) ? ppms_[index] : 0.0f; 
}

const char* GasSensorManager::getSensorName(uint8_t index) const { 
    return (index < 8) ? SENSOR_DATABASE[index].nome : "UNKNOWN"; 
}

bool GasSensorManager::isModuleOnline(uint8_t moduleIdx) const {
    return (moduleIdx < 2) ? moduleOnline_[moduleIdx] : false;
}

bool GasSensorManager::isSensorPresent(uint8_t index) const {
    return (index < 8) ? sensorConnected_[index] : false;
}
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

constexpr uint8_t GasSensorManager::ADS_ADDRS[2];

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

bool GasSensorManager::initModule(uint8_t modIdx) {
    if (modIdx >= 2) return false;
    
    Wire.beginTransmission(ADS_ADDRS[modIdx]);
    byte error = Wire.endTransmission();

    if (error == 0) {
        if (ads_[modIdx].begin(ADS_ADDRS[modIdx])) {
            ads_[modIdx].setGain(GAIN_TWOTHIRDS); // +/- 6.144V (1 bit = 0.1875mV)
            ads_[modIdx].setDataRate(RATE_ADS1115_128SPS); // Taxa estável para evitar ruído
            moduleOnline_[modIdx] = true;
            return true;
        }
    }
    moduleOnline_[modIdx] = false;
    return false;
}

bool GasSensorManager::begin(uint32_t timeoutMs, uint32_t clockFreq) {
    // 1. Inicia I2C e força clock reduzido (100kHz ou 50kHz) para aliviar o conversor de nível
    Wire.begin(sdaPin_, sclPin_);
    Wire.setClock(clockFreq);
    Wire.setTimeOut(timeoutMs);

    delay(50); // Aguarda estabilização da fonte 5V após pico de partida dos aquecedores MQ

    bool aoMenosUmEncontrado = false;
    for (int i = 0; i < 2; i++) {
        if (initModule(i)) {
            Serial.printf("[I2C GAS] ADS1115 0x%X ONLINE\n", ADS_ADDRS[i]);
            aoMenosUmEncontrado = true;
        } else {
            Serial.printf("[I2C GAS] FALHA: ADS1115 0x%X OFFLINE no boot!\n", ADS_ADDRS[i]);
        }
    }
    return aoMenosUmEncontrado;
}

void GasSensorManager::update() {
    if (millis() - lastReadTime_ < 1000) return; // Atualiza a 1 Hz
    lastReadTime_ = millis();

    int idx = 0;
    for (int mod = 0; mod < 2; mod++) {
        // Verifica em tempo real se o módulo continua respondendo no barramento
        Wire.beginTransmission(ADS_ADDRS[mod]);
        if (Wire.endTransmission() != 0) {
            moduleOnline_[mod] = false;
        } else if (!moduleOnline_[mod]) {
            // Auto-recuperação: se o módulo voltou a responder após queda de tensão, reinicializa!
            initModule(mod);
        }

        // Se o módulo estiver realmente desconectado/travado, zera os canais dele e pula
        if (!moduleOnline_[mod]) {
            for (int ch = 0; ch < 4; ch++) {
                voltages_[idx] = 0.0f;
                ppms_[idx] = 0.0f;
                sensorConnected_[idx] = false;
                idx++;
            }
            continue;
        }

        // Leitura sequencial com pequeno intervalo entre canais do multiplexador interno do ADS1115
        for (int ch = 0; ch < 4; ch++) {
            delay(2); // Aguarda estabilização do canal selecionado no ADS1115
            int16_t adc = ads_[mod].readADC_SingleEnded(ch);
            float v = ads_[mod].computeVolts(adc);

            if (v < TENSAO_MINIMA_SENSOR_PRESENTE || adc <= 0) {
                voltages_[idx] = 0.0f;
                ppms_[idx] = 0.0f;
                sensorConnected_[idx] = false;
            } else {
                sensorConnected_[idx] = true;
                v = constrain(v, 0.02f, 4.98f);
                voltages_[idx] = v;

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

void GasSensorManager::printDiagnostics() const {
    Serial.printf("[DIAG GAS] ADS 0x48: %s | ADS 0x49: %s\n", 
                  moduleOnline_[0] ? "ONLINE" : "OFFLINE", 
                  moduleOnline_[1] ? "ONLINE" : "OFFLINE");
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
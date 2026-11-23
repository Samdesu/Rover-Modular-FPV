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

constexpr uint8_t GasSensorManager::ADS_ADDRS[GasSensorManager::NUM_MODULES];

GasSensorManager::GasSensorManager(uint8_t sdaPin, uint8_t sclPin)
    : sdaPin_(sdaPin), sclPin_(sclPin), lastReadTime_(0) {
    for (uint8_t i = 0; i < NUM_MODULES; i++) {
        moduleOnline_[i] = false;
    }
    for (uint8_t i = 0; i < NUM_SENSORS; i++) {
        voltages_[i] = 0.0f;
        ppms_[i] = 0.0f;
        sensorConnected_[i] = false;
    }
}

bool GasSensorManager::initModule(uint8_t modIdx) {
    if (modIdx >= NUM_MODULES) return false;

    Wire.beginTransmission(ADS_ADDRS[modIdx]);
    uint8_t error = Wire.endTransmission();

    if (error == 0 && ads_[modIdx].begin(ADS_ADDRS[modIdx])) {
        ads_[modIdx].setGain(GAIN_TWOTHIRDS);          // +/- 6.144V (0.1875 mV/bit)
        ads_[modIdx].setDataRate(RATE_ADS1115_128SPS); // Taxa estável contra ruído
        moduleOnline_[modIdx] = true;
        return true;
    }

    moduleOnline_[modIdx] = false;
    return false;
}

bool GasSensorManager::begin(uint32_t timeoutMs, uint32_t clockFreq) {
    Wire.begin(sdaPin_, sclPin_);
    Wire.setClock(clockFreq);
    Wire.setTimeOut(timeoutMs);

    delay(50); // Estabilização da linha de 5V após partida dos aquecedores MQ

    bool aoMenosUmEncontrado = false;
    for (uint8_t i = 0; i < NUM_MODULES; i++) {
        if (initModule(i)) {
            aoMenosUmEncontrado = true;
        }
    }
    return aoMenosUmEncontrado;
}

void GasSensorManager::update() {
    if (millis() - lastReadTime_ < READ_INTERVAL_MS) return;
    lastReadTime_ = millis();

    uint8_t idx = 0;
    for (uint8_t mod = 0; mod < NUM_MODULES; mod++) {
        Wire.beginTransmission(ADS_ADDRS[mod]);
        if (Wire.endTransmission() != 0) {
            moduleOnline_[mod] = false;
        } else if (!moduleOnline_[mod]) {
            // Auto-recuperação caso o módulo volte a responder no barramento
            initModule(mod);
        }

        if (!moduleOnline_[mod]) {
            for (uint8_t ch = 0; ch < 4; ch++) {
                voltages_[idx] = 0.0f;
                ppms_[idx] = 0.0f;
                sensorConnected_[idx] = false;
                idx++;
            }
            continue;
        }

        for (uint8_t ch = 0; ch < 4; ch++) {
            delay(2); // Tempo de acomodação do multiplexador interno com conversor lógico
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

                float rs = SENSOR_DATABASE[idx].RL * ((5.0f - v) / v);
                float ratio = rs / SENSOR_DATABASE[idx].R0;

                if (ratio > 0.0f) {
                    float ppm = SENSOR_DATABASE[idx].a * powf(ratio, SENSOR_DATABASE[idx].b);
                    ppms_[idx] = isfinite(ppm) ? ppm : 0.0f;
                } else {
                    ppms_[idx] = 0.0f;
                }
            }
            idx++;
        }
    }
}

void GasSensorManager::printDiagnostics(Stream& out) const {
    out.printf("[DIAG GAS] ADS 0x48: %s | ADS 0x49: %s\n",
               moduleOnline_[0] ? "ONLINE" : "OFFLINE",
               moduleOnline_[1] ? "ONLINE" : "OFFLINE");
}

float GasSensorManager::getVoltage(uint8_t index) const {
    return (index < NUM_SENSORS) ? voltages_[index] : 0.0f;
}

float GasSensorManager::getPPM(uint8_t index) const {
    return (index < NUM_SENSORS) ? ppms_[index] : 0.0f;
}

const char* GasSensorManager::getSensorName(uint8_t index) const {
    return (index < NUM_SENSORS) ? SENSOR_DATABASE[index].nome : "UNKNOWN";
}

bool GasSensorManager::isModuleOnline(uint8_t moduleIdx) const {
    return (moduleIdx < NUM_MODULES) ? moduleOnline_[moduleIdx] : false;
}

bool GasSensorManager::isSensorPresent(uint8_t index) const {
    return (index < NUM_SENSORS) ? sensorConnected_[index] : false;
}
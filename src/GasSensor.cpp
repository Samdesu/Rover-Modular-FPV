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
    for (int i = 0; i < 8; i++) {
        voltages_[i] = 0.0f;
        ppms_[i] = 0.0f;
    }
}

bool GasSensorManager::begin() {
    Wire.begin(sdaPin_, sclPin_);
    const uint8_t addrs[2] = {0x48, 0x49};
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        if (!ads_[i].begin(addrs[i])) {
            ok = false;
        } else {
            ads_[i].setGain(GAIN_TWOTHIRDS);
        }
    }
    return ok;
}

void GasSensorManager::update() {
    if (millis() - lastReadTime_ < 2000) return;
    lastReadTime_ = millis();

    int idx = 0;
    for (int mod = 0; mod < 2; mod++) {
        for (int ch = 0; ch < 4; ch++) {
            int16_t adc = ads_[mod].readADC_SingleEnded(ch);
            float v = ads_[mod].computeVolts(adc);
            v = constrain(v, 0.01f, 4.99f);
            voltages_[idx] = v;

            float Rs = SENSOR_DATABASE[idx].RL * ((5.0f - v) / v);
            ppms_[idx] = SENSOR_DATABASE[idx].a * pow(Rs / SENSOR_DATABASE[idx].R0, SENSOR_DATABASE[idx].b);
            idx++;
        }
    }
}

float GasSensorManager::getVoltage(uint8_t index) const { return (index < 8) ? voltages_[index] : 0.0f; }
float GasSensorManager::getPPM(uint8_t index) const     { return (index < 8) ? ppms_[index] : 0.0f; }
const char* GasSensorManager::getSensorName(uint8_t index) const { return (index < 8) ? SENSOR_DATABASE[index].nome : "UNKNOWN"; }
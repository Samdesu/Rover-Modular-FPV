#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

struct GasSensorParams {
    const char* nome;
    float RL;
    float R0;
    float a;
    float b;
};

class GasSensorManager {
public:
    GasSensorManager(uint8_t sdaPin, uint8_t sclPin);
    bool begin();
    void update();
    float getVoltage(uint8_t index) const;
    float getPPM(uint8_t index) const;
    const char* getSensorName(uint8_t index) const;

private:
    uint8_t sdaPin_;
    uint8_t sclPin_;
    Adafruit_ADS1115 ads_[2];
    float voltages_[8];
    float ppms_[8];
    unsigned long lastReadTime_;
};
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
    
    // Inicializa I2C com timeout e clock reduzido (padrão 100kHz para estabilidade no conversor lógico)
    bool begin(uint32_t timeoutMs = 50, uint32_t clockFreq = 100000);
    void update();
    
    // Getters de leitura
    float getVoltage(uint8_t index) const;
    float getPPM(uint8_t index) const;
    const char* getSensorName(uint8_t index) const;
    
    // Verificações de integridade e diagnóstico
    bool isModuleOnline(uint8_t moduleIdx) const;
    bool isSensorPresent(uint8_t index) const;
    void printDiagnostics(Stream& out) const;

private:
    static constexpr uint8_t NUM_MODULES = 2;
    static constexpr uint8_t NUM_SENSORS = 8;
    static constexpr uint8_t ADS_ADDRS[NUM_MODULES] = {0x48, 0x49};
    static constexpr float TENSAO_MINIMA_SENSOR_PRESENTE = 0.02f;
    static constexpr unsigned long READ_INTERVAL_MS = 1000;

    uint8_t sdaPin_;
    uint8_t sclPin_;
    Adafruit_ADS1115 ads_[NUM_MODULES];

    bool moduleOnline_[NUM_MODULES];
    bool sensorConnected_[NUM_SENSORS];

    float voltages_[NUM_SENSORS];
    float ppms_[NUM_SENSORS];
    unsigned long lastReadTime_;

    bool initModule(uint8_t modIdx);
};
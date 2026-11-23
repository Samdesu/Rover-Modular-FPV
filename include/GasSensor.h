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
    
    bool begin(uint32_t timeoutMs = 50);
    void update();
    
    // Getters de leitura
    float getVoltage(uint8_t index) const;
    float getPPM(uint8_t index) const;
    const char* getSensorName(uint8_t index) const;
    
    // Verificações de integridade e diagnóstico
    bool isModuleOnline(uint8_t moduleIdx) const;
    bool isSensorPresent(uint8_t index) const;
    void printDiagnostics() const;
    bool isModuleOnline(uint8_t moduleIdx) const;
    bool isSensorPresent(uint8_t index) const;

private:
    uint8_t sdaPin_;
    uint8_t sclPin_;
    Adafruit_ADS1115 ads_[2];
    
    bool moduleOnline_[2];       // Status atual dos módulos 0x48 e 0x49
    bool sensorConnected_[8];     // Status individual das 8 portas analógicas
    
    bool moduleOnline_[2];      
    bool sensorConnected_[8];
    float voltages_[8];
    float ppms_[8];
    static constexpr float TENSAO_MINIMA_SENSOR_PRESENTE = 0.08f;
    unsigned long lastReadTime_;

    bool initModule(uint8_t modIdx);

    // Reduzido para 0.02V para evitar cortar sensores frios ou com queda de tensão na matriz
    static constexpr float TENSAO_MINIMA_SENSOR_PRESENTE = 0.02f;
    static constexpr uint8_t ADS_ADDRS[2] = {0x48, 0x49};
};
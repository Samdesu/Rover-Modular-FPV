#pragma once

#ifndef GAS_SENSOR_MANAGER_H
#define GAS_SENSOR_MANAGER_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

class GasSensorManager {
private:
    // Array para os 3 modulos ADS1115
    Adafruit_ADS1115 ads[3];
    uint8_t addresses[3];
    
    // Buffer interno para as 12 leituras de tensão
    float gasReadings[12];

public:
    // Construtor: Inicializa com os enderecos I2C padrao (GND, VDD, SDA)
    GasSensorManager(uint8_t addr1 = 0x48, uint8_t addr2 = 0x49, uint8_t addr3 = 0x4A);
    
    // Inicializa o barramento I2C e configura os modulos
    bool begin(uint8_t sdaPin = 21, uint8_t sclPin = 22);
    
    // Processamento assincrono (deve ser chamado no loop da Task)
    void update();
    
    // Getters para obter os dados processados de forma segura
    float getReading(uint8_t sensorIndex) const;
    const float* getAllReadings() const;
};

#endif
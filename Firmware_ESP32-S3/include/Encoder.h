#ifndef ROVER_ENCODER_H
#define ROVER_ENCODER_H

#include <Arduino.h>
#include <ESP32Encoder.h>

class RoverEncoder {
private:
    ESP32Encoder encoder;
    uint8_t pinA;
    uint8_t pinB;
    float gearRatio;
    int pprBase;
    float cpr;
    
    unsigned long lastTime;
    int64_t lastCount;
    float currentRPM;

public:
    // Construtor: Inicializa com pinos e taxa de redução. pprBase tem valor padrão de 12.
    RoverEncoder(uint8_t pinA, uint8_t pinB, float gearRatio, int pprBase = 12);
    
    // Configura o hardware do PCNT
    void begin();
    
    // Atualiza os cálculos matemáticos (deve ser chamado no loop)
    void update();
    
    // Getters para obter os dados processados
    float getRPM() const;
    int64_t getPosition() const;
    
    // Zera a contagem e os tempos
    void reset();
};

#endif
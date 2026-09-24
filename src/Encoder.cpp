#include "Encoder.h"

RoverEncoder::RoverEncoder(uint8_t pinA, uint8_t pinB, float gearRatio, int pprBase) {
    this->pinA = pinA;
    this->pinB = pinB;
    this->gearRatio = gearRatio;
    this->pprBase = pprBase;
    
    // Cálculo do CPR (Counts Per Revolution) da Roda Baseado na Física do Motor
    this->cpr = pprBase * 4 * gearRatio; 
    
    this->lastTime = 0;
    this->lastCount = 0;
    this->currentRPM = 0.0;
}

void RoverEncoder::begin() {
    // Configura os resistores de pull-up internos
    ESP32Encoder::useInternalWeakPullResistors = UP;
    
    // Inicia a contagem de quadratura total
    encoder.attachFullQuad(pinA, pinB);
    encoder.clearCount();
    
    lastTime = millis();
    lastCount = 0;
}

void RoverEncoder::update() {
    unsigned long currentTime = millis();
    unsigned long dt = currentTime - lastTime;
    
    // Atualiza a matemática de RPM a cada 100ms (10Hz) para estabilidade
    if (dt >= 100) { 
        int64_t currentCount = encoder.getCount();
        int64_t deltaPulses = currentCount - lastCount;
        
        // Converte milissegundos para minutos
        float dt_min = dt / 60000.0;
        
        // Calcula a Rotação Por Minuto do eixo final (roda)
        currentRPM = (deltaPulses / cpr) / dt_min;
        
        lastCount = currentCount;
        lastTime = currentTime;
    }
}

float RoverEncoder::getRPM() const {
    return currentRPM;
}

int64_t RoverEncoder::getPosition() const {
    // A biblioteca ESP32Encoder não declara getCount() como const.
    return const_cast<ESP32Encoder&>(encoder).getCount();
}

void RoverEncoder::reset() {
    encoder.clearCount();
    lastCount = 0;
    lastTime = millis();
    currentRPM = 0.0;
}
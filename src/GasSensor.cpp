#include "include/GasSensor.h"

GasSensorManager::GasSensorManager(uint8_t addr1, uint8_t addr2, uint8_t addr3) {
    addresses[0] = addr1;
    addresses[1] = addr2;
    addresses[2] = addr3;
    
    // Zera o buffer na inicializacao
    for(int i = 0; i < 12; i++) {
        gasReadings[i] = 0.0f;
    }
}

bool GasSensorManager::begin(uint8_t sdaPin, uint8_t sclPin) {
    // Inicia a Wire com os pinos especificos da sua montagem
    Wire.begin(sdaPin, sclPin);
    
    bool allSuccess = true;
    
    // Varre e inicializa as 3 placas
    for (int i = 0; i < 3; i++) {
        if (!ads[i].begin(addresses[i])) {
            allSuccess = false; 
        }
        // Ganho obrigatorio para ler os 5V dos sensores MQ/MP
        ads[i].setGain(GAIN_TWOTHIRDS); 
    }
    
    return allSuccess;
}

void GasSensorManager::update() {
    int index = 0;
    
    // Varre os 3 modulos
    for (int modulo = 0; modulo < 3; modulo++) {
        // Varre os 4 canais de cada modulo
        for (int canal = 0; canal < 4; canal++) {
            int16_t adcBruto = ads[modulo].readADC_SingleEnded(canal);
            gasReadings[index] = ads[modulo].computeVolts(adcBruto);
            index++;
        }
    }
}

float GasSensorManager::getReading(uint8_t sensorIndex) const {
    if(sensorIndex < 12) {
        return gasReadings[sensorIndex];
    }
    return -1.0f; // Retorna erro caso peca um indice invalido
}

const float* GasSensorManager::getAllReadings() const {
    return gasReadings; // Retorna o ponteiro do array completo para o micro-ROS
}
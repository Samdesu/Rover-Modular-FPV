#pragma once
#include <Arduino.h>
#include "Encoder.h"

struct MotorChannel {
    uint8_t pinPWM;
    uint8_t pinIN1;
    uint8_t pinIN2;
    RoverEncoder* encoder;
    int velAtual;
    int sentidoFisico;
    bool isBraking;
    unsigned long brakeStartTime;
    int64_t ultimaPosEncoder;
    unsigned long tempoUltimaLeitura;
    unsigned long tempoUltimoDegrau;
};

class LocomotionDriver {
public:
    LocomotionDriver(RoverEncoder& enc1, RoverEncoder& enc2, RoverEncoder& enc3, RoverEncoder& enc4);
    void begin();
    void update();
    void driveBlocked(int x, int y, int z);
    void setRawWheelSpeeds(int m1, int m2, int m3, int m4);
    void emergencyStop();
    void printDebug();
    int getTargetSpeed(uint8_t index) const { return (index < 4) ? targetSpeeds_[index] : 0; }
    int getActualSpeed(uint8_t index) const { return (index < 4) ? motors_[index].velAtual : 0; }
    bool isMotorBraking(uint8_t index) const { return (index < 4) ? motors_[index].isBraking : false; }

private:
    MotorChannel motors_[4];
    int targetSpeeds_[4];

    void processMotorPhysics(uint8_t idx, int velocidadeAlvo);
};
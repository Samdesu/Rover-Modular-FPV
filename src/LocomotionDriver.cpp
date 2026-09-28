#include "LocomotionDriver.h"
#include "boards/hw_v1.h"

LocomotionDriver::LocomotionDriver(RoverEncoder& enc1, RoverEncoder& enc2, RoverEncoder& enc3, RoverEncoder& enc4) {
    using namespace RoverHardware;
    motors_[0] = {ENA_M1, IN1_M1, IN2_M1, &enc1, 0, 0, false, 0, 0, 0, 0};
    motors_[1] = {ENB_M2, IN3_M2, IN4_M2, &enc2, 0, 0, false, 0, 0, 0, 0};
    motors_[2] = {ENA_M3, IN1_M3, IN2_M3, &enc3, 0, 0, false, 0, 0, 0, 0};
    motors_[3] = {ENB_M4, IN3_M4, IN4_M4, &enc4, 0, 0, false, 0, 0, 0, 0};

    for (int i = 0; i < 4; i++) targetSpeeds_[i] = 0;
}

void LocomotionDriver::begin() {
    analogWriteFrequency(5000); 

    for (int i = 0; i < 4; i++) {
        pinMode(motors_[i].pinIN1, OUTPUT);
        pinMode(motors_[i].pinIN2, OUTPUT);
        pinMode(motors_[i].pinPWM, OUTPUT);
    }
    emergencyStop();
}

void LocomotionDriver::driveBlocked(int x, int y, int z) {
    int absX = abs(x);
    int absY = abs(y);
    int absZ = abs(z);

    const int LIMIAR_MINIMO = 60;
    const int LIMIAR_DIAG_50 = 120;
    int vel = max(absX, absY);

    bool ehDiagonal = (absX >= LIMIAR_DIAG_50) && (absY >= LIMIAR_DIAG_50);

    if (ehDiagonal) {
        if (y > 0 && x > 0)       setRawWheelSpeeds(vel, 0, 0, vel);
        else if (y > 0 && x < 0)  setRawWheelSpeeds(0, vel, vel, 0);
        else if (y < 0 && x > 0)  setRawWheelSpeeds(0, -vel, -vel, 0);
        else if (y < 0 && x < 0)  setRawWheelSpeeds(-vel, 0, 0, -vel);
    } else if (absY > absX && absY >= LIMIAR_MINIMO) {
        if (y > 0) setRawWheelSpeeds(vel, vel, vel, vel);
        else       setRawWheelSpeeds(-vel, -vel, -vel, -vel);
    } else if (absX >= absY && absX >= LIMIAR_MINIMO) {
        if (x > 0) setRawWheelSpeeds(vel, -vel, -vel, vel);
        else       setRawWheelSpeeds(-vel, vel, vel, -vel);
    } else if (absZ >= LIMIAR_MINIMO) {
        if (z > 0) setRawWheelSpeeds(absZ, -absZ, absZ, -absZ);
        else       setRawWheelSpeeds(-absZ, absZ, -absZ, absZ);
    } else {
        setRawWheelSpeeds(0, 0, 0, 0);
    }
}

void LocomotionDriver::setRawWheelSpeeds(int m1, int m2, int m3, int m4) {
    targetSpeeds_[0] = m1;
    targetSpeeds_[1] = m2;
    targetSpeeds_[2] = m3;
    targetSpeeds_[3] = m4;
}

void LocomotionDriver::update() {
    for (uint8_t i = 0; i < 4; i++) {
        processMotorPhysics(i, targetSpeeds_[i]);
    }
}

void LocomotionDriver::processMotorPhysics(uint8_t idx, int velocidadeAlvo) {
    MotorChannel& m = motors_[idx];
    velocidadeAlvo = constrain(velocidadeAlvo, -255, 255);
    int dirAlvo = (velocidadeAlvo > 0) ? 1 : ((velocidadeAlvo < 0) ? -1 : 0);

    if (m.isBraking) {
        if (abs(m.velAtual) > 0) {
            if (millis() - m.tempoUltimoDegrau > 5) {
                m.velAtual = (m.velAtual > 0) ? m.velAtual - 15 : m.velAtual + 15;
                if (abs(m.velAtual) < 15) m.velAtual = 0;
                analogWrite(m.pinPWM, abs(m.velAtual));
                m.tempoUltimoDegrau = millis();
            }
            return;
        } else {
            analogWrite(m.pinPWM, 0);
            digitalWrite(m.pinIN1, LOW);
            digitalWrite(m.pinIN2, LOW);

            if (millis() - m.tempoUltimaLeitura > 20) {
                int64_t posAtual = m.encoder->getPosition();
                bool parou = (posAtual == m.ultimaPosEncoder);
                bool timeout = (millis() - m.brakeStartTime >= 250);

                if (parou || timeout) {
                    m.isBraking = false;
                    m.sentidoFisico = 0;
                } else {
                    m.ultimaPosEncoder = posAtual;
                }
                m.tempoUltimaLeitura = millis();
            }
            return;
        }
    }

    if (m.sentidoFisico != 0 && dirAlvo != 0 && m.sentidoFisico != dirAlvo) {
        m.isBraking = true;
        m.brakeStartTime = millis();
        return;
    }

    if (velocidadeAlvo > 0) {
        digitalWrite(m.pinIN1, HIGH);
        digitalWrite(m.pinIN2, LOW);
        analogWrite(m.pinPWM, velocidadeAlvo);
        m.sentidoFisico = 1;
    } else if (velocidadeAlvo < 0) {
        digitalWrite(m.pinIN1, LOW);
        digitalWrite(m.pinIN2, HIGH);
        analogWrite(m.pinPWM, abs(velocidadeAlvo));
        m.sentidoFisico = -1;
    } else {
        digitalWrite(m.pinIN1, LOW);
        digitalWrite(m.pinIN2, LOW);
        analogWrite(m.pinPWM, 0);
        m.sentidoFisico = 0;
    }

    m.velAtual = velocidadeAlvo;
}

void LocomotionDriver::emergencyStop() {
    for (int i = 0; i < 4; i++) {
        targetSpeeds_[i] = 0;
        motors_[i].velAtual = 0;
        motors_[i].isBraking = false;
        motors_[i].sentidoFisico = 0;
        analogWrite(motors_[i].pinPWM, 0);
        digitalWrite(motors_[i].pinIN1, LOW);
        digitalWrite(motors_[i].pinIN2, LOW);
    }
}

void LocomotionDriver::printDebug() {
    Serial.printf("[MOTORES] Alvos: [M1:%4d | M2:%4d | M3:%4d | M4:%4d] | Freio: [%d %d %d %d]\n",
                  targetSpeeds_[0], targetSpeeds_[1], targetSpeeds_[2], targetSpeeds_[3],
                  motors_[0].isBraking, motors_[1].isBraking, motors_[2].isBraking, motors_[3].isBraking);
}
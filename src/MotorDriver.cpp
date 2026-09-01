#include "MotorDriver.h"

//Drivers XY-160D
RoverMotor::RoverMotor(int pwm, int in1, int in2, ESP32Encoder& enc) 
    : pinPWM(pwm), pinoIN1(in1), pinoIN2(in2), encoder(enc) {
    velAtual = 0;
    sentidoFisico = 0;
    isBraking = false;
    ultimaVelocidadeEnviada = -300;
    tempoUltimoDegrau = 0;
    ultimaPosEncoder = 0;
    tempoUltimaLeitura = 0;
}

void RoverMotor::begin() {
    pinMode(pinoIN1, OUTPUT);
    pinMode(pinoIN2, OUTPUT);
    pinMode(pinPWM, OUTPUT);
    analogWriteFrequency(pinPWM, 5000);
    parar();
}

void RoverMotor::parar() {
    analogWrite(pinPWM, 0);
    digitalWrite(pinoIN1, LOW);
    digitalWrite(pinoIN2, LOW);
    velAtual = 0;
    isBraking = false;
    sentidoFisico = 0;
}

void RoverMotor::atualizar(int velocidadeAlvo) {
    velocidadeAlvo = constrain(velocidadeAlvo, -255, 255);
    int dirAlvo = (velocidadeAlvo > 0) ? 1 : ((velocidadeAlvo < 0) ? -1 : 0);

    // ESTADO DE FRENAGEM E TRAVA FÍSICA
    if (isBraking) {
        if (abs(velAtual) > 0) {
            if (millis() - tempoUltimoDegrau > 5) { 
                velAtual = (velAtual > 0) ? velAtual - 5 : velAtual + 5;
                if (abs(velAtual) < 5) velAtual = 0; 
                analogWrite(pinPWM, abs(velAtual));
                tempoUltimoDegrau = millis();
            }
            return; 
        } 
        else {
            analogWrite(pinPWM, 0); 
            digitalWrite(pinoIN1, LOW);
            digitalWrite(pinoIN2, LOW);

            if (millis() - tempoUltimaLeitura > 20) {
                long posAtual = encoder.getCount();
                if (posAtual != ultimaPosEncoder) {
                    ultimaPosEncoder = posAtual; 
                } else {
                    isBraking = false; 
                    sentidoFisico = 0; 
                }
                tempoUltimaLeitura = millis();
            }
            return;
        }
    }

    // DETECÇÃO DA INVERSÃO BRUSCA (Gatilho)
    if (sentidoFisico != 0 && dirAlvo != 0 && sentidoFisico != dirAlvo) {
        isBraking = true;
        return;
    }

    // APLICAÇÃO SEGURA DO PWM
    if (velocidadeAlvo != ultimaVelocidadeEnviada) {
        if (velocidadeAlvo > 0) {
            digitalWrite(pinoIN1, HIGH);
            digitalWrite(pinoIN2, LOW);
            analogWrite(pinPWM, velocidadeAlvo);
            sentidoFisico = 1;
        } else if (velocidadeAlvo < 0) {
            digitalWrite(pinoIN1, LOW);
            digitalWrite(pinoIN2, HIGH);
            analogWrite(pinPWM, abs(velocidadeAlvo));
            sentidoFisico = -1;
        } else {
            digitalWrite(pinoIN1, LOW);
            digitalWrite(pinoIN2, LOW);
            analogWrite(pinPWM, 0);
        }
        ultimaVelocidadeEnviada = velocidadeAlvo;
    }
    
    if (!isBraking) velAtual = velocidadeAlvo;
}
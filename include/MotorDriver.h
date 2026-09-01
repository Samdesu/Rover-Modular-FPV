#pragma once

//Drivers XY-160D
#ifndef ROVER_MOTOR_H
#define ROVER_MOTOR_H

#include <Arduino.h>
#include <ESP32Encoder.h>

class RoverMotor {
private:
    int pinPWM;
    int pinoIN1;
    int pinoIN2;
    ESP32Encoder& encoder; // Injeção de dependência

    // Variáveis de estado exclusivas deste motor
    int velAtual;
    int sentidoFisico;
    bool isBraking;
    int ultimaVelocidadeEnviada;
    unsigned long tempoUltimoDegrau;
    long ultimaPosEncoder;
    unsigned long tempoUltimaLeitura;

public:
    RoverMotor(int pwm, int in1, int in2, ESP32Encoder& enc);
    void begin();
    void atualizar(int velocidadeAlvo);
    void parar();
};

#endif
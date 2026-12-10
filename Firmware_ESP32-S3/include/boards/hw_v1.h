#pragma once
#include <Arduino.h>

// ==============================================================================
// ARQUIVO DE DEFINIÇÃO DE HARDWARE - IFB - ROVER
// Placa: ESP32-S3
// Arquitetura: FreeRTOS + micro-ROS + Motores Mecanum (Drivers XY-160D)
// ==============================================================================
namespace RoverHardware {
    // ------------------------------------------------------------------------------
    // 1. BARRAMENTO I2C (Sensores de Gás via ADS1115)
    // ------------------------------------------------------------------------------
    constexpr uint8_t I2C_SDA_PIN = 2; 
    constexpr uint8_t I2C_SCL_PIN = 1; 

    // ------------------------------------------------------------------------------
    // 2. COMUNICAÇÃO SERIAL (UART)
    // ------------------------------------------------------------------------------
    // Rádio ELRS (UART 1 - CRSF)
    constexpr uint8_t ELRS_RX_PIN = 47; 
    constexpr uint8_t ELRS_TX_PIN = 48; 

    // GPS M10 (UART 2)
    // Utilizando pinos seguros que não interferem no Boot ou JTAG
    constexpr uint8_t GPS_RX_PIN = 16; 
    constexpr uint8_t GPS_TX_PIN = 17; 

    // Micro-ROS (USB Nativo / CDC)
    // O cabo USB já utiliza fisicamente os pinos 19 (D-) e 20 (D+) da ESP32-S3.

    // ------------------------------------------------------------------------------
    // 3. ATUADORES EXTRAS
    // ------------------------------------------------------------------------------
    // Servo Motor (Atuador Linear do Sensor de Solo)
    constexpr uint8_t SERVO_SOLO_PIN = 3; 

    // ------------------------------------------------------------------------------
    // 4. DRIVERS DE MOTOR (XY-160D - 3 Pinos por motor)
    // ------------------------------------------------------------------------------
    // Eixo Dianteiro (Driver 1)
    constexpr uint8_t ENA_M1 = 4;  // PWM Motor 1 (Frente Esq)
    constexpr uint8_t IN1_M1 = 5;  // Dir A Motor 1
    constexpr uint8_t IN2_M1 = 6;  // Dir B Motor 1

    constexpr uint8_t ENB_M2 = 7;  // PWM Motor 2 (Frente Dir)
    constexpr uint8_t IN3_M2 = 35; // Dir A Motor 2
    constexpr uint8_t IN4_M2 = 36; // Dir B Motor 2

    // Eixo Traseiro (Driver 2)
    constexpr uint8_t ENA_M3 = 37; // PWM Motor 3 (Trás Esq)
    constexpr uint8_t IN1_M3 = 38; // Dir A Motor 3
    constexpr uint8_t IN2_M3 = 39; // Dir B Motor 3

    constexpr uint8_t ENB_M4 = 40; // PWM Motor 4 (Trás Dir)
    constexpr uint8_t IN3_M4 = 41; // Dir A Motor 4
    constexpr uint8_t IN4_M4 = 42; // Dir B Motor 4

    // ------------------------------------------------------------------------------
    // 5. ENCODERS (Leitura via PCNT)
    // ------------------------------------------------------------------------------
    constexpr uint8_t PINA_M1 = 8;  // Fase A Motor 1
    constexpr uint8_t PINB_M1 = 9;  // Fase B Motor 1

    constexpr uint8_t PINA_M2 = 10; // Fase A Motor 2
    constexpr uint8_t PINB_M2 = 11; // Fase B Motor 2

    constexpr uint8_t PINA_M3 = 12; // Fase A Motor 3
    constexpr uint8_t PINB_M3 = 13; // Fase B Motor 3

    constexpr uint8_t PINA_M4 = 14; // Fase A Motor 4
    constexpr uint8_t PINB_M4 = 21; // Fase B Motor 4
}
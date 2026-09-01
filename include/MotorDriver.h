#ifndef MOTOR_DRIVER_H
#define MOTOR_DRIVER_H

#include <Arduino.h>

class MotorDriver {
public:
    MotorDriver(uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4,
                uint8_t in5, uint8_t in6, uint8_t in7, uint8_t in8);
    void begin();
    void setSpeeds(int m1, int m2, int m3, int m4); // Faixa: -255 a +255
    void emergencyStop();

private:
    uint8_t pins_[8];
    void applyDrive(uint8_t pinA, uint8_t pinB, int speed);
};

#endif
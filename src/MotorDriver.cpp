#include "MotorDriver.h"

MotorDriver::MotorDriver(uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4,
                         uint8_t in5, uint8_t in6, uint8_t in7, uint8_t in8) {
    pins_[0] = in1; pins_[1] = in2; pins_[2] = in3; pins_[3] = in4;
    pins_[4] = in5; pins_[5] = in6; pins_[6] = in7; pins_[7] = in8;
}

void MotorDriver::begin() {
    for (int i = 0; i < 8; i++) {
        pinMode(pins_[i], OUTPUT);
        analogWrite(pins_[i], 0);
    }
}

void MotorDriver::applyDrive(uint8_t pinA, uint8_t pinB, int speed) {
    speed = constrain(speed, -255, 255);
    if (speed > 0) {
        analogWrite(pinA, speed);
        analogWrite(pinB, 0);
    } else if (speed < 0) {
        analogWrite(pinA, 0);
        analogWrite(pinB, abs(speed));
    } else {
        analogWrite(pinA, 0);
        analogWrite(pinB, 0);
    }
}

void MotorDriver::setSpeeds(int m1, int m2, int m3, int m4) {
    applyDrive(pins_[0], pins_[1], m1);
    applyDrive(pins_[2], pins_[3], m2);
    applyDrive(pins_[4], pins_[5], m3);
    applyDrive(pins_[6], pins_[7], m4);
}

void MotorDriver::emergencyStop() {
    setSpeeds(0, 0, 0, 0);
}
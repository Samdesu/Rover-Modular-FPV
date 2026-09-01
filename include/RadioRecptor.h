#pragma once

#ifndef ROVER_RADIO_H
#define ROVER_RADIO_H

#include <Arduino.h>
#include <HardwareSerial.h>
#include <AlfredoCRSF.h>

class RoverRadio {
private:
    HardwareSerial* crsfSerial;
    AlfredoCRSF crsf;
    int processarCanal(int rawValue);

public:
    RoverRadio(HardwareSerial* serialPort);
    void begin(uint32_t baudRate, int rxPin, int txPin);
    void update();
    bool isLinkUp();
    bool isArmed();
    void getComandos(int &x, int &y, int &z);
};

#endif
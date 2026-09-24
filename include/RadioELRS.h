#pragma once
#include <Arduino.h>
#include <HardwareSerial.h>
#include <AlfredoCRSF.h>

class RadioELRS {
public:
    RadioELRS(HardwareSerial& serialPort, uint8_t rxPin, uint8_t txPin);
    void begin();
    void update();
    bool isConnected() const;
    bool isArmed() const;
    int getAxisX();
    int getAxisY();
    int getAxisZ();
    int getChannelRaw(uint8_t ch);

private:
    HardwareSerial& serial_;
    uint8_t rxPin_;
    uint8_t txPin_;
    AlfredoCRSF crsf_;

    int processAxis(int rawValue);
};
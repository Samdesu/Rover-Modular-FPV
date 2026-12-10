#pragma once
#include <Arduino.h>
#include <HardwareSerial.h>
#include <TinyGPSPlus.h>

class GPS {
public:
    GPS(HardwareSerial& serialPort, uint8_t rxPin, uint8_t txPin, uint32_t baudRate = 9600);
    void begin();
    void update();
    bool hasFix() const;
    double getLatitude() const;
    double getLongitude() const;
    float getAltitude() const;
    uint32_t getSatellites() const;
    float getSpeedKmh() const;

private:
    HardwareSerial& serial_;
    uint8_t rxPin_;
    uint8_t txPin_;
    uint32_t baud_;
    TinyGPSPlus parser_;
};
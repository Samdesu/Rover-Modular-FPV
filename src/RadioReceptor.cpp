#include "include/RadioReceptor.h"

RoverRadio::RoverRadio(HardwareSerial* serialPort) {
    crsfSerial = serialPort;
}

void RoverRadio::begin(uint32_t baudRate, int rxPin, int txPin) {
    crsfSerial->begin(baudRate, SERIAL_8N1, rxPin, txPin);
    crsf.begin(*crsfSerial);
}

void RoverRadio::update() {
    crsf.update();
}

bool RoverRadio::isLinkUp() {
    return crsf.isLinkUp();
}

bool RoverRadio::isArmed() {
    return (crsf.getChannel(5) > 1500);
}

void RoverRadio::getComandos(int &x, int &y, int &z) {
    int roll_raw  = crsf.getChannel(1);
    int pitch_raw = crsf.getChannel(2);
    int yaw_raw   = crsf.getChannel(4);

    x = processarCanal(roll_raw);
    y = processarCanal(pitch_raw);
    z = processarCanal(yaw_raw);
}

int RoverRadio::processarCanal(int rawValue) {
    if (rawValue < 900 || rawValue > 2100) return 0;
    if (abs(rawValue - 1500) < 50) return 0;
    return map(rawValue, 1000, 2000, -255, 255);
}
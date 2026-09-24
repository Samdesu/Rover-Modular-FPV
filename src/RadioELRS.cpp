#include "RadioELRS.h"

RadioELRS::RadioELRS(HardwareSerial& serialPort, uint8_t rxPin, uint8_t txPin)
    : serial_(serialPort), rxPin_(rxPin), txPin_(txPin) {}

void RadioELRS::begin() {
    serial_.begin(CRSF_BAUDRATE, SERIAL_8N1, rxPin_, txPin_);
    crsf_.begin(serial_);
}

void RadioELRS::update() {
    crsf_.update();
}

bool RadioELRS::isConnected() const {
    return crsf_.isLinkUp();
}

bool RadioELRS::isArmed() const {
    return (crsf_.getChannel(5) > 1500);
}

int RadioELRS::getChannelRaw(uint8_t ch) {
    return crsf_.getChannel(ch);
}

int RadioELRS::getAxisX() { return processAxis(crsf_.getChannel(1)); }
int RadioELRS::getAxisY() { return processAxis(crsf_.getChannel(2)); }
int RadioELRS::getAxisZ() { return processAxis(crsf_.getChannel(4)); }

int RadioELRS::processAxis(int rawValue) {
    if (rawValue < 900 || rawValue > 2100) return 0;
    if (abs(rawValue - 1500) < 50) return 0;
    return map(rawValue, 1000, 2000, -255, 255);
}
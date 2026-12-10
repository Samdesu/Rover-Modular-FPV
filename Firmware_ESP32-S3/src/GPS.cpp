#include "GPS.h"

GPS::GPS(HardwareSerial& serialPort, uint8_t rxPin, uint8_t txPin, uint32_t baudRate)
    : serial_(serialPort), rxPin_(rxPin), txPin_(txPin), baud_(baudRate) {}

void GPS::begin() {
    serial_.begin(baud_, SERIAL_8N1, rxPin_, txPin_);
}

void GPS::update() {
    while (serial_.available() > 0) {
        parser_.encode(serial_.read());
    }
}

bool GPS::hasFix() const {
    return parser_.location.isValid();
}

double GPS::getLatitude() const {
    return const_cast<TinyGPSLocation&>(parser_.location).lat();
}
double GPS::getLongitude() const {
    return const_cast<TinyGPSLocation&>(parser_.location).lng();
}
float GPS::getAltitude() const {
    return const_cast<TinyGPSAltitude&>(parser_.altitude).meters();
}
uint32_t GPS::getSatellites() const {
    return const_cast<TinyGPSInteger&>(parser_.satellites).value();
}
float GPS::getSpeedKmh() const {
    return const_cast<TinyGPSSpeed&>(parser_.speed).kmph();
}
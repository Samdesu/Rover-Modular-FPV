#pragma once
#include <Arduino.h>
#include <Stream.h>
#include "RadioELRS.h"
#include "LocomotionDriver.h"
#include "Encoder.h"
#include "GPS.h"
#include "GasSensor.h"
#include "MissionController.h"

class TelemetryManager {
public:
    TelemetryManager(Stream& port,
                     RadioELRS& radio,
                     MissionController& supervisor,
                     LocomotionDriver& chassis,
                     RoverEncoder& enc1, RoverEncoder& enc2, RoverEncoder& enc3, RoverEncoder& enc4,
                     GPS& gps,
                     GasSensorManager& gases,
                     uint32_t sendIntervalMs = 100); // 10 Hz por padrão

    void begin();
    void update();

private:
    Stream& serialPort_;
    RadioELRS& radio_;
    MissionController& supervisor_;
    LocomotionDriver& chassis_;
    RoverEncoder& enc1_;
    RoverEncoder& enc2_;
    RoverEncoder& enc3_;
    RoverEncoder& enc4_;
    GPS& gps_;
    GasSensorManager& gases_;

    uint32_t intervalMs_;
    unsigned long lastSendTime_;

    void serializeAndSend();
};
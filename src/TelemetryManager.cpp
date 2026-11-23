#include "TelemetryManager.h"

TelemetryManager::TelemetryManager(Stream& port,
                                   RadioELRS& radio,
                                   MissionController& supervisor,
                                   LocomotionDriver& chassis,
                                   RoverEncoder& enc1, RoverEncoder& enc2, RoverEncoder& enc3, RoverEncoder& enc4,
                                   GPS& gps,
                                   GasSensorManager& gases,
                                   uint32_t sendIntervalMs)
    : serialPort_(port), radio_(radio), supervisor_(supervisor), chassis_(chassis),
      enc1_(enc1), enc2_(enc2), enc3_(enc3), enc4_(enc4),
      gps_(gps), gases_(gases), intervalMs_(sendIntervalMs), lastSendTime_(0) {}

void TelemetryManager::begin() {
    lastSendTime_ = millis();
}

void TelemetryManager::update() {
    if (millis() - lastSendTime_ >= intervalMs_) {
        lastSendTime_ = millis();
        serializeAndSend();
    }
}

void TelemetryManager::serializeAndSend() {
    // 1. Identificação do Modo de Operação
    const char* modoStr = (supervisor_.getCurrentMode() == OperationMode::MANUAL_TELEOP) ? "MANUAL" :
                          (supervisor_.getCurrentMode() == OperationMode::AUTONOMOUS_MISSION) ? "MISSION" : "FAILSAFE";

    // 2. Buffer estático para envio em linha única
    char jsonBuffer[600];

    int written = snprintf(jsonBuffer, sizeof(jsonBuffer),
        "{"
            "\"ts\":%lu,"
            "\"radio\":{\"link\":%s,\"arm\":%s,\"mode\":\"%s\",\"x\":%d,\"y\":%d,\"z\":%d},"
            "\"motors\":{\"tgt\":[%d,%d,%d,%d],\"brk\":[%d,%d,%d,%d]},"
            "\"enc\":[%lld,%lld,%lld,%lld],"
            "\"gps\":{\"fix\":%s,\"sats\":%u,\"lat\":%.6f,\"lng\":%.6f,\"alt\":%.1f,\"spd\":%.1f},"
            "\"gas_ppm\":[%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f]"
        "}\n",
        millis(),
        radio_.isConnected() ? "true" : "false",
        radio_.isArmed() ? "true" : "false",
        modoStr,
        radio_.getAxisX(),
        radio_.getAxisY(),
        radio_.getAxisZ(),
        chassis_.getTargetSpeed(0), chassis_.getTargetSpeed(1), chassis_.getTargetSpeed(2), chassis_.getTargetSpeed(3),
        chassis_.isMotorBraking(0), chassis_.isMotorBraking(1), chassis_.isMotorBraking(2), chassis_.isMotorBraking(3),
        (long long)enc1_.getPosition(), (long long)enc2_.getPosition(), (long long)enc3_.getPosition(), (long long)enc4_.getPosition(),
        gps_.hasFix() ? "true" : "false",
        gps_.getSatellites(),
        gps_.getLatitude(),
        gps_.getLongitude(),
        gps_.getAltitude(),
        gps_.getSpeedKmh(),
        gases_.getPPM(0), gases_.getPPM(1), gases_.getPPM(2), gases_.getPPM(3),
        gases_.getPPM(4), gases_.getPPM(5), gases_.getPPM(6), gases_.getPPM(7)
    );

    if (written > 0 && written < (int)sizeof(jsonBuffer)) {
        serialPort_.print(jsonBuffer);
    }
}
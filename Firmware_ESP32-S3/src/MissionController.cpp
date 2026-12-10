#include "MissionController.h"

MissionController::MissionController(RadioELRS& radio, LocomotionDriver& driver)
    : radio_(radio), driver_(driver), currentMode_(OperationMode::FAILSAFE_STOP),
      autoX_(0), autoY_(0), autoZ_(0) {}

void MissionController::setAutonomousTarget(int x, int y, int z) {
    autoX_ = x;
    autoY_ = y;
    autoZ_ = z;
}

OperationMode MissionController::getCurrentMode() const {
    return currentMode_;
}

void MissionController::update() {
    // 1. Checagem de Failsafe: se o rádio cair ou não estiver armado -> Bloqueio imediato
    if (!radio_.isConnected() || !radio_.isArmed()) {
        currentMode_ = OperationMode::FAILSAFE_STOP;
        driver_.emergencyStop();
        return;
    }

    // 2. Chave de Modo (Ex: Canal 6 do RadioMaster Pocket)
    // < 1400: Modo Manual | >= 1400: Modo Missão/Autônomo
    int modeSwitch = radio_.getChannelRaw(6);

    if (modeSwitch > 1400) {
        currentMode_ = OperationMode::AUTONOMOUS_MISSION;
        executeAutonomous();
    } else {
        currentMode_ = OperationMode::MANUAL_TELEOP;
        executeManual();
    }
}

void MissionController::executeManual() {
    int x = radio_.getAxisX();
    int y = radio_.getAxisY();
    int z = radio_.getAxisZ();
    driver_.driveBlocked(x, y, z);
}

void MissionController::executeAutonomous() {
    // Aplica os comandos definidos pela Raspberry Pi 5 / micro-ROS
    driver_.driveBlocked(autoX_, autoY_, autoZ_);
}
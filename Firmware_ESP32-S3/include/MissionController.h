#pragma once
#include <Arduino.h>
#include "RadioELRS.h"
#include "LocomotionDriver.h"

enum class OperationMode {
    FAILSAFE_STOP,
    MANUAL_TELEOP,
    AUTONOMOUS_MISSION
};

class MissionController {
public:
    MissionController(RadioELRS& radio, LocomotionDriver& driver);
    void update();
    OperationMode getCurrentMode() const;

    // Interface para injeção de comandos vindos do ROS2 (/cmd_vel)
    void setAutonomousTarget(int x, int y, int z);

private:
    RadioELRS& radio_;
    LocomotionDriver& driver_;
    OperationMode currentMode_;

    int autoX_;
    int autoY_;
    int autoZ_;

    void executeManual();
    void executeAutonomous();
};
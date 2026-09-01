#pragma once

#ifndef MECANUM_KINEMATICS_H
#define MECANUM_KINEMATICS_H

#include <Arduino.h>

class MecanumKinematics {
public:
    static void calcularMotores(int x, int y, int z, int &m1, int &m2, int &m3, int &m4) {
        m1 = y + x + z; 
        m2 = y - x - z; 
        m3 = y - x + z; 
        m4 = y + x - z; 

        int maxSpeed = max({abs(m1), abs(m2), abs(m3), abs(m4)});

        if (maxSpeed > 255) {
            m1 = (m1 * 255) / maxSpeed;
            m2 = (m2 * 255) / maxSpeed;
            m3 = (m3 * 255) / maxSpeed;
            m4 = (m4 * 255) / maxSpeed;
        }
    }
};

#endif
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#include <unistd.h>
#include <opencv2/opencv.hpp>
#include <chrono>
#include <functional>
#include "ldlidar_driver.h"

using namespace ldlidar;

// Função exigida pelo driver para carimbar o tempo das amostras em nanossegundos
uint64_t ObterTimestampNs(void) {
    auto agora = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(agora.time_since_epoch()).count();
}

int main(int argc, char **argv) {
    // Usa a porta passada pelo supervisor do servidor web (ou /dev/ttyUSB0 por padrão)
    std::string port_name = (argc > 1) ? argv[1] : "/dev/ttyUSB0";
    uint32_t baudrate = 230400;

    // Ajuste fino caso o suporte físico do LiDAR tenha algum desvio angular (em graus)
    const double offset_angular_graus = 0.0;

    LDLidarDriver* driver = new LDLidarDriver();

    // 1. REGISTRO OBRIGATÓRIO DO TIMESTAMP ANTES DO START
    driver->RegisterGetTimestampFunctional(std::bind(&ObterTimestampNs));

    // 2. Inicia comunicação serial com o perfil LD_19
    if (!driver->Start(LDType::LD_19, port_name, baudrate, COMM_SERIAL_MODE)) {
        std::cerr << "[!] Falha ao conectar ao LiDAR na porta " << port_name << std::endl;
        delete driver;
        return -1;
    }

    if (!driver->WaitLidarCommConnect(3000)) {
        std::cerr << "[!] LiDAR nao respondeu no tempo limite." << std::endl;
        driver->Stop();
        delete driver;
        return -1;
    }

    std::cout << "[*] LiDAR conectado em " << port_name << ". Escrevendo mapa em /dev/shm/lidar_map.jpg..." << std::endl;

    Points2D laser_scan;
    const int img_size = 500;
    const int cx = img_size / 2;
    const int cy = img_size / 2;
    const double escala_px_por_metro = 40.0; // 40 px por metro (~6m visíveis)

    while (driver->IsOk()) {
        if (driver->GetLaserScanData(laser_scan, 1000) == LidarStatus::NORMAL) {
            cv::Mat map_img = cv::Mat::zeros(img_size, img_size, CV_8UC3);
            map_img.setTo(cv::Scalar(24, 26, 32)); // Fundo escuro

            // Anéis de referência métrica (1m a 5m)
            for (int r = 1; r <= 5; ++r) {
                int raio_px = static_cast<int>(r * escala_px_por_metro);
                cv::circle(map_img, cv::Point(cx, cy), raio_px, cv::Scalar(60, 65, 80), 1, cv::LINE_AA);
                cv::putText(map_img, std::to_string(r) + "m", cv::Point(cx + 4, cy - raio_px - 4),
                            cv::FONT_HERSHEY_SIMPLEX, 0.35, cv::Scalar(120, 130, 150), 1);
            }

            // Eixos centrais
            cv::line(map_img, cv::Point(cx, 0), cv::Point(cx, img_size), cv::Scalar(40, 45, 55), 1);
            cv::line(map_img, cv::Point(0, cy), cv::Point(img_size, cy), cv::Scalar(40, 45, 55), 1);

            // Plota os pontos detectados (0° = cima/frente, 90° = direita, 180° = baixo, 270° = esquerda)
            for (const auto& pt : laser_scan) {
                double dist_m = pt.distance / 1000.0;

                if (dist_m > 0.05 && dist_m <= 8.0 && pt.intensity > 15) {
                    double ang_rad = (pt.angle + offset_angular_graus) * (M_PI / 180.0);

                    int px = static_cast<int>(cx + (dist_m * escala_px_por_metro * std::sin(ang_rad)));
                    int py = static_cast<int>(cy - (dist_m * escala_px_por_metro * std::cos(ang_rad)));

                    if (px >= 0 && px < img_size && py >= 0 && py < img_size) {
                        cv::circle(map_img, cv::Point(px, py), 1, cv::Scalar(204, 255, 0), -1);
                    }
                }
            }

            // Seta roxa indicando a frente do Rover (para cima) e ponto central
            cv::arrowedLine(map_img, cv::Point(cx, cy), cv::Point(cx, cy - 30),
                            cv::Scalar(200, 70, 150), 2, cv::LINE_AA, 0, 0.35);
            cv::circle(map_img, cv::Point(cx, cy), 4, cv::Scalar(0, 0, 255), -1);

            // Gravação atômica na memória RAM (/dev/shm) para evitar leitura de frame corrompido
            if (cv::imwrite("/dev/shm/lidar_map_tmp.jpg", map_img)) {
                std::rename("/dev/shm/lidar_map_tmp.jpg", "/dev/shm/lidar_map.jpg");
            }
        }
        usleep(30000); // ~30ms de intervalo
    }

    driver->Stop();
    delete driver;
    return 0;
}

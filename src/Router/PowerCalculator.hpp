#pragma once
#include <iostream>
#include "../Structure/Structure.hpp"

inline constexpr double RHO_20 = 1.68e-8; // 銅的電阻率在20°C，單位：歐姆·米
inline constexpr double alpha = 0.0039; // 銅的溫度係數，單位：1/°C
inline constexpr double BASE_TEMPERATURE = 96.9; // 基準溫度，單位：°C，約等於370K
inline constexpr double Area = 8e-14; // 線路截面積，假設為2um * 4um = 8e-14 m²，單位：平方米
inline constexpr double I_rms = 0.01; // RMS電流，假設為10mA，單位：安培

inline std::vector<std::vector<double>> calWirePower(const Graph& graph, const double tile_w, const double tile_h) {
    std::vector<std::vector<double>> wirePower;
    wirePower.resize(graph.height, std::vector<double>(graph.width, 0.0));

    for (const auto& net : graph.nets) {
        int start_x = net.pins[0].x;;
        int start_y = net.pins[0].y;
        double L = 0; // 線路長度，單位：米
        double rho = RHO_20 * (1 + alpha * (BASE_TEMPERATURE - 20.0)); // 根據起點溫度計算電阻率
        for (const auto& point : net.path) {
            if (point.x == start_x && point.y == start_y) {
                continue;
            }
            if (point.x != start_x) {
                L = static_cast<double>(std::abs(point.x - start_x) * tile_w);
            }
            if (point.y != start_y) {
                L = static_cast<double>(std::abs(point.y - start_y) * tile_h);
            }
            
            double R = rho * L / Area; // 計算線路電阻
            double P = R * I_rms * I_rms; // 計算線路功率

            wirePower[start_y][start_x] += 0.5 * P;
            wirePower[point.y][point.x] += 0.5 * P;


            start_x = point.x;
            start_y = point.y;
        }
    }

    return wirePower;
}

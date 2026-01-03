#pragma once

#include <string>
#include <vector>
#include "../Structure/Structure.hpp"

std::vector<std::vector<double>> hotspot_temperature_grid(
    const thermalFiles& files,
    std::vector<std::vector<double>>& interconnect_power_map
);

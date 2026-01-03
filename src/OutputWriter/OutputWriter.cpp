#include "OutputWriter.hpp"
#include <fstream>
#include <iostream>
#include <algorithm>

int calWL(const Net& net) {
    int wl = 0;
    for (size_t i = 1; i < net.path.size(); i++) {
        wl += std::abs(net.path[i].x - net.path[i - 1].x) + std::abs(net.path[i].y - net.path[i - 1].y);
    }
    return wl;
}

void writeSegments(std::ofstream& fout, const Net& net) {
    if (net.path.empty()) return;
    const auto& path = net.path;

    int frontX = path[0].x;
    int frontY = path[0].y;
    int backX = path[0].x;
    int backY = path[0].y;

    // 初始方向
    int dirX = path[1].x - path[0].x;
    int dirY = path[1].y - path[0].y;
    for (size_t i = 1; i < path.size(); i++) {
        int currX = path[i].x;
        int currY = path[i].y;

        // 下一個方向
        int nextDirX = currX - backX;
        int nextDirY = currY - backY;

        if ((nextDirX != dirX) || (nextDirY != dirY)) {
            // 輸出前一段路徑
            fout <<"Segment " << frontX << " " << frontY << " " << backX << " " << backY << "\n";
            // 更新起點為當前點
            frontX = backX;
            frontY = backY;
            // 更新方向
            dirX = nextDirX;
            dirY = nextDirY;
        }
        backX = currX;
        backY = currY;
    }
    // 輸出最後一段路徑
    fout <<"Segment " << frontX << " " << frontY << " " << backX << " " << backY << "\n";
}

void OutputWriter(const std::string& outPath, const Graph& graph) {
    std::ofstream fout (outPath);
    if (!fout.is_open()) {
        std::cerr << "[OutputWriter] Error: Unable to open output file: " << outPath << "\n";
        return;
    }

    int totalWL = 0;
    for (const auto& net : graph.nets) {
        totalWL += calWL(net);
    }
    fout << "Wirelength " << totalWL << "\n";

    for (const auto& net : graph.nets) {
        fout << "Net " << net.name << "\n";
        writeSegments(fout, net);
    }

    std::cout << "[OutputWriter] Total Wirelength: " << totalWL << "\n";
}

#pragma once
#include "../Structure/Structure.hpp"
#include "../Timer/Timer.hpp"
#include "../HotSpot/temper.hpp"
#include "../Router/PowerCalculator.hpp"
#include "../OutputWriter/OutputWriter.hpp"
#include <vector>
#include <iostream>
#include <cfloat>
#include <queue>
#include <unordered_set>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <random>
#include <numeric>

class Router {
public:
    Router(Graph& g, uint32_t seed = 124);
    void run(Graph& graph, const thermalFiles& tFiles);
    int getTotalOverflow(const Graph& graph);

private:
    Graph& graph_;
    std::mt19937 rng_;
    struct cell {
        int x;
        int y;
        double gCost; // Cost from start to this cell
        double hCost; // Heuristic cost to destination
        double cost;
        cell* parent; // Pointer to parent cell for path reconstruction

        cell(int x_val, int y_val)
            : x(x_val), y(y_val), gCost(FLT_MAX), hCost(FLT_MAX), cost(FLT_MAX), parent(nullptr) {};
    };
    struct simpleCell {
        int x;
        int y;
        double cost;
        simpleCell* parent; // Pointer to parent cell for path reconstruction
        simpleCell(int x_val, int y_val)
            : x(x_val), y(y_val), cost(FLT_MAX), parent(nullptr) {};
    };

    struct PairCompare {
        bool operator()(const std::pair<double, cell*>& a,
                        const std::pair<double, cell*>& b) const {
            return a.first > b.first; // 讓 priority_queue 變成 min-heap
        }
    };
    struct SimplePairCompare {
        bool operator()(const std::pair<double, simpleCell*>& a,
                        const std::pair<double, simpleCell*>& b) const {
            return a.first > b.first; // 讓 priority_queue 變成 min-heap
        }
    };

    Edge* getEdge(int x1, int y1, int x2, int y2);
    double calEdgeCost(Edge* edge, int iteration, int x, int y);
    void aStarScearch(Net& net, std::vector<std::vector<cell*>>& cellGraph, int iteration = 0);
    void tracePath(Net& net, std::vector<std::vector<cell*>>& cellGraph);
    void tracePath(Net& net, std::vector<std::vector<simpleCell*>>& cellGraph);
    void clearCellGraph(std::vector<std::vector<cell*>>& cellGraph);
    void clearCellGraph(std::vector<std::vector<simpleCell*>>& cellGraph);
    void MainStage(int iteration = 0);
    void RefinementStage();
    void nonoverflowSearch(Net& net, std::vector<std::vector<simpleCell*>>& cellGraph);
};

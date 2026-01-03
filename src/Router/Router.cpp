#include "Router.hpp"

Router::Router(Graph& g, uint32_t seed) : graph_(g), rng_(seed){}

static void report_hot_nets(const Graph& graph, double hot_ratio, bool exclude_endpoints = false) {
    if (graph.temperature_map.empty() || graph.temperature_map[0].empty()) {
        std::cerr << "[Router] Temperature map is empty; skip hot-net report.\n";
        return;
    }
    int h = static_cast<int>(graph.temperature_map.size());
    int w = static_cast<int>(graph.temperature_map[0].size());
    if (h != graph.height || w != graph.width) {
        std::cerr << "[Router] Temperature map size mismatch; skip hot-net report.\n";
        return;
    }

    std::vector<double> temps;
    temps.reserve(static_cast<size_t>(h) * static_cast<size_t>(w));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            temps.push_back(graph.temperature_map[y][x]);
        }
    }
    if (temps.empty()) {
        std::cerr << "[Router] Temperature map is empty; skip hot-net report.\n";
        return;
    }

    size_t total = temps.size();
    size_t hot_count = static_cast<size_t>(std::ceil(total * hot_ratio));
    if (hot_count == 0) {
        hot_count = 1;
    }
    size_t cutoff_idx = total - hot_count;
    std::nth_element(temps.begin(), temps.begin() + cutoff_idx, temps.end());
    double threshold = temps[cutoff_idx];

    std::vector<std::vector<bool>> hot(h, std::vector<bool>(w, false));
    std::cout << "[Router] Hot tiles (temp >= " << threshold << "):\n";
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            hot[y][x] = graph.temperature_map[y][x] >= threshold;
            if (hot[y][x]) {
                std::cout << "(" << x << ", " << y << ") ";
            }
        }
    }
    std::cout << "\n";

    int hot_nets = 0;
    int srcORdestInHot = 0;
    long long hot_segments = 0;
    long long total_segments = 0;
    for (const auto& net : graph.nets) {
        const auto& path = net.path;
        if (path.empty()) continue;

        bool srcInHot = false;
        bool destInHot = false;
        bool hit = false;
        // Check source pin
        const auto& src = net.pins[0];
        if (src.y >= 0 && src.y < h && src.x >= 0 && src.x < w && hot[src.y][src.x]) {
            srcInHot = true;
        } 
        // Check destination pin
        const auto& dest = net.pins[1];
        if (dest.y >= 0 && dest.y < h && dest.x >= 0 && dest.x < w && hot[dest.y][dest.x]) {
            destInHot = true;
        }
        for (const auto& pt : net.path) {
            if (pt.y >= 0 && pt.y < h && pt.x >= 0 && pt.x < w && hot[pt.y][pt.x]) {
                hit = true;
                break;
            }
        }
        if (srcInHot || destInHot) {
            srcORdestInHot++;
        }
        if (hit) {
            hot_nets++;
        }

        // Count segments
        if (path.size() >= 2) {
            for (size_t i = 1; i < path.size(); ++i) {
                if (exclude_endpoints) {
                    if (i == 1) continue;                 // segment touching source
                    if (i == path.size() - 1) continue;   // segment touching destination
                }

                total_segments++;
                const auto& p1 = path[i - 1];
                const auto& p2 = path[i];
                // 這裡的判定：segment 只要「任一端點」在 hot tile，就算 hot segment
                bool p1_hot = (p1.y >= 0 && p1.y < h && p1.x >= 0 && p1.x < w && hot[p1.y][p1.x]);
                bool p2_hot = (p2.y >= 0 && p2.y < h && p2.x >= 0 && p2.x < w && hot[p2.y][p2.x]);
                if (p1_hot || p2_hot) hot_segments++;
            }
        }
    }

    std::cout << "[Router] Nets crossing top " << (hot_ratio * 100.0)
              << "% hot tiles: " << hot_nets << "/" << graph.nets.size() << "\n";
    std::cout << "[Router] Nets with source or destination in top " << (hot_ratio * 100.0)
              << "% hot tiles: " << srcORdestInHot << "/" << graph.nets.size() << "\n";
    std::cout << "[Router] Wire segments in top " << (hot_ratio * 100.0)
              << "% hot tiles: " << hot_segments << "/" << total_segments << "\n";
}

void Router::clearCellGraph(std::vector<std::vector<cell*>>& cellGraph) {
    for (auto& row : cellGraph) {
        for (cell* c : row) {
            delete c;
        }
    }
    cellGraph.clear();
}
void Router::clearCellGraph(std::vector<std::vector<simpleCell*>>& cellGraph) {
    for (auto& row : cellGraph) {
        for (simpleCell* c : row) {
            delete c;
        }
    }
    cellGraph.clear();
}

double mDist(int x1, int y1, int x2, int y2) {
    return std::abs(x1 - x2) + std::abs(y1 - y2);
}

int Router::getTotalOverflow(const Graph& graph) {
    int totalOverflow = 0;
    // Check horizontal edges
    for (int y = 0; y < graph.height; y++) {
        for (int x = 0; x < graph.width - 1; x++) {
            const Edge& edge = graph.h_edges[y][x];
            if (edge.demand > edge.capacity) {
                totalOverflow += (edge.demand - edge.capacity);
            }
        }
    }
    // Check vertical edges
    for (int y = 0; y < graph.height - 1; y++) {
        for (int x = 0; x < graph.width; x++) {
            const Edge& edge = graph.v_edges[y][x];
            if (edge.demand > edge.capacity) {
                totalOverflow += (edge.demand - edge.capacity);
            }
        }
    }
    return totalOverflow;
}

Edge* Router::getEdge(int x1, int y1, int x2, int y2) {
    if (x1 == x2) {
        // Vertical edge
        int minY = std::min(y1, y2);
        return &graph_.v_edges[minY][x1];
    } else if (y1 == y2) {
        // Horizontal edge
        int minX = std::min(x1, x2);
        return &graph_.h_edges[y1][minX];
    }
    return nullptr; // Invalid edge
}

double Router::calEdgeCost(Edge* edge, int iteration, int x, int y) {
    // === congestion / history（你原本的）===
    double his = edge->historyCost;
    if (edge->demand + 1 > edge->capacity) his += 1.0;
    if (his < 1.0) his = 1.0;

    double amplify = 1.0;
    int k1 = 3;
    if (graph_.width * graph_.height > 200 * 200) { amplify = 2.0; k1 = 2; }

    double util = (double)(edge->demand + 1) / (double)edge->capacity;
    double cong = std::pow(util * amplify, k1) * his;

    // === thermal ===
    double t = graph_.tNorm_map[y][x];          // 假設已在 [0,1]
    t = std::max(0.0, std::min(1.0, t));

    // 推薦：只懲罰高溫區（例如 t0=0.7，你也可以用 top5% 對應的 t0）
    const double t0 = 0.5;
    t = t > t0 ? t : 0.0;

    const double wT = 50.0;   // 先從 10~100 試，比較直覺：每走一步多 10~100 的代價
    const double p  = 2.0;    // p 越大，高溫越痛
    double tempCost = wT * std::pow(t, p);
    // === base wirelength per step ===
    return 1.0 + cong + tempCost;
}

double calSimpleCost(Edge* edge) {
    if (edge->demand + 1 > edge->capacity) {
        return 1.0;
    }
    return 0.0;
}

void Router::tracePath(Net& net, std::vector<std::vector<cell*>>& cellGraph) {
    // int sx = net.pins[0].x;
    // int sy = net.pins[0].y;
    int dx = net.pins[1].x;
    int dy = net.pins[1].y;

    cell* current = cellGraph[dy][dx];
    net.edges.clear();
    net.path.clear();

    std::vector<cell*> stack;
    stack.reserve(graph_.width + graph_.height);
    while (current != nullptr) {
        stack.push_back(current);
        current = current->parent;
    }

    cell* prev = nullptr;
    for (int i = (int)stack.size() - 1; i >= 0; i--) {
        cell* cur = stack[i];
        net.path.emplace_back(cur->x, cur->y);
        
        if (prev != nullptr) {
            Edge* edge = getEdge(prev->x, prev->y, cur->x, cur->y);
            edge->demand += 1;
            edge->netIds.push_back(net.id);
            net.edges.push_back(edge);
        }
        prev = cur;
    }
}
void Router::tracePath(Net& net, std::vector<std::vector<simpleCell*>>& cellGraph) {
    // int sx = net.pins[0].x;
    // int sy = net.pins[0].y;
    int dx = net.pins[1].x;
    int dy = net.pins[1].y;

    simpleCell* current = cellGraph[dy][dx];
    net.edges.clear();
    net.path.clear();

    std::vector<simpleCell*> stack;
    stack.reserve(graph_.width + graph_.height);
    while (current != nullptr) {
        stack.push_back(current);
        current = current->parent;
    }

    simpleCell* prev = nullptr;
    for (int i = (int)stack.size() - 1; i >= 0; i--) {
        simpleCell* cur = stack[i];
        net.path.emplace_back(cur->x, cur->y);
        
        if (prev != nullptr) {
            Edge* edge = getEdge(prev->x, prev->y, cur->x, cur->y);
            edge->demand += 1;
            edge->netIds.push_back(net.id);
            net.edges.push_back(edge);
        }
        prev = cur;
    }
}

void Router::aStarScearch(Net& net, std::vector<std::vector<cell*>>& cellGraph, int iteration) {
    //  A* routing algorithm implementation
    Pin& src = net.pins[0];
    Pin& dest = net.pins[1];
    if (src.x == dest.x && src.y == dest.y) return;

    std::vector<std::vector<bool>> visited(graph_.height, std::vector<bool>(graph_.width, false));

    cell* startCell = new cell(src.x, src.y);
    startCell->gCost = 0.0;
    startCell->hCost = 0.0;
    startCell->cost = 0.0;
    cellGraph[src.y][src.x] = startCell;

    // Open list for A* (min-heap based on cost)
    std::priority_queue<std::pair<double, cell*>, std::vector<std::pair<double, cell*>>, PairCompare> pqueue;
    pqueue.push(std::make_pair(0.0, startCell));

    // bool foundDest = false;
    while(!pqueue.empty()) {
        double topCost = pqueue.top().first;
        cell* currentCell = pqueue.top().second;
        pqueue.pop();

        if (currentCell->cost != topCost) {
            continue; // Skip if this cell has been updated with a lower cost
        }

        int x = currentCell->x;
        int y = currentCell->y;
        visited[y][x] = true;

        // Check if destination is reached
        if (x == dest.x && y == dest.y) { 
            // foundDest = true; 
            break; 
        }

        // Explore neighbors (up, down, left, right)
        std::vector<std::pair<int, int>> directions = {{0,1}, {1,0}, {0,-1}, {-1,0}};
        for (auto& dir : directions) {
            int newX = x + dir.first;
            int newY = y + dir.second;

            // Check bounds
            if (newX < 0 || newX >= graph_.width || newY < 0 || newY >= graph_.height) {
                continue;
            }

            if (!visited[newY][newX]) {
                cell* neighborCell = cellGraph[newY][newX];
                Edge* edge = getEdge(x, y, newX, newY);
                
                double edgeCost = calEdgeCost(edge, iteration, newX, newY);
                double gNew = currentCell->gCost + edgeCost;
                double hNew = mDist(newX, newY, dest.x, dest.y);
                double costNew = gNew + hNew;

                if (neighborCell == nullptr) {
                    neighborCell = new cell(newX, newY);
                    cellGraph[newY][newX] = neighborCell;
                }

                if (costNew < neighborCell->cost) {
                    neighborCell->gCost = gNew;
                    neighborCell->hCost = hNew;
                    neighborCell->cost = costNew;
                    neighborCell->parent = currentCell;

                    pqueue.push(std::make_pair(costNew, neighborCell));
                }
            }
        }
    }
    return;
}

void Router::MainStage(int iteration) {
    // Find all overflowed edges
    std::vector<Edge*> overflowEdges;
    overflowEdges.reserve(graph_.width * graph_.height * 2);
    for (int y = 0; y < graph_.height; y++) {
        for (int x = 0; x < graph_.width - 1; x++) {
            Edge& edge = graph_.h_edges[y][x];
            if (edge.overflow()) {
                edge.historyCost += 1.0;
                overflowEdges.push_back(&edge); 
            }
        }
    }
    for (int y = 0; y < graph_.height - 1; y++) {
        for (int x = 0; x < graph_.width; x++) {
            Edge& edge = graph_.v_edges[y][x];
            if (edge.overflow()) {
                edge.historyCost += 1.0;
                overflowEdges.push_back(&edge);
            }
        }
    }

    // sort overflowEdges by demand - capacity descending
    std::sort(overflowEdges.begin(), overflowEdges.end(), [](Edge* a, Edge* b) {
        return (a->demand - a->capacity) > (b->demand - b->capacity);
    });

    // Reroute overflowed nets
    std::unordered_set<int> reroutedNetsSet;
    std::vector<int> reroutedNets;
    for (auto& edge : overflowEdges) {
        reroutedNetsSet.insert(edge->netIds.begin(), edge->netIds.end());
    }
    reroutedNets.assign(reroutedNetsSet.begin(), reroutedNetsSet.end());
    std::shuffle(reroutedNets.begin(), reroutedNets.end(), rng_);
    for (auto& netId : reroutedNets) {
        Net& net = graph_.nets[netId];

        // Remove current path's demand
        for (auto& e : net.edges) {
            e->demand -= 1;
            e->netIds.erase(std::remove(e->netIds.begin(), e->netIds.end(), net.id), e->netIds.end());
        }
        net.edges.clear();
        net.path.clear();

        // Reroute the net
        std::vector<std::vector<cell*>> cellGraph(graph_.height, std::vector<cell*>(graph_.width, nullptr));
        aStarScearch(net, cellGraph, iteration);
        tracePath(net, cellGraph);
        clearCellGraph(cellGraph);
    }
}

void Router::nonoverflowSearch(Net& net, std::vector<std::vector<simpleCell*>>& cellGraph) {
    // Similar to aStarScearch but only consider non-overflow edges
    Pin& src = net.pins[0];
    Pin& dest = net.pins[1];
    if (src.x == dest.x && src.y == dest.y) return;

    std::vector<std::vector<bool>> visited(graph_.height, std::vector<bool>(graph_.width, false));

    simpleCell* startCell = new simpleCell(src.x, src.y);
    startCell->cost = 0.0;
    cellGraph[src.y][src.x] = startCell;

    // Open list for A* (min-heap based on cost)
    std::priority_queue<std::pair<double, simpleCell*>, std::vector<std::pair<double, simpleCell*>>, SimplePairCompare> pqueue;
    pqueue.push(std::make_pair(0.0, startCell));

    // bool foundDest = false;
    while(!pqueue.empty()) {
        double topCost = pqueue.top().first;
        simpleCell* currentCell = pqueue.top().second;
        pqueue.pop();

        if (currentCell->cost != topCost) {
            continue; // Skip if this cell has been updated with a lower cost
        }

        int x = currentCell->x;
        int y = currentCell->y;
        visited[y][x] = true;

        // Check if destination is reached
        if (x == dest.x && y == dest.y) { 
            // foundDest = true; 
            break; 
        }

        // Explore neighbors (up, down, left, right)
        std::vector<std::pair<int, int>> directions = {{0,1}, {1,0}, {0,-1}, {-1,0}};
        for (auto& dir : directions) {
            int newX = x + dir.first;
            int newY = y + dir.second;

            // Check bounds
            if (newX < 0 || newX >= graph_.width || newY < 0 || newY >= graph_.height) {
                continue;
            }

            if (!visited[newY][newX]) {
                Edge* edge = getEdge(x, y, newX, newY);
                double costNew = currentCell->cost + calSimpleCost(edge);
                simpleCell* neighborCell = cellGraph[newY][newX];

                if (neighborCell == nullptr) {
                    neighborCell = new simpleCell(newX, newY);
                    cellGraph[newY][newX] = neighborCell;
                }

                if (costNew < neighborCell->cost) {
                    neighborCell->cost = costNew;
                    neighborCell->parent = currentCell;

                    pqueue.push(std::make_pair(costNew, neighborCell));
                }
            }
        }
    }
    return;
}

void Router::RefinementStage() {
    // Find all overflowed edges
    std::vector<Edge*> overflowEdges;
    overflowEdges.reserve(graph_.width * graph_.height * 2);
    for (int y = 0; y < graph_.height; y++) {
        for (int x = 0; x < graph_.width - 1; x++) {
            Edge& edge = graph_.h_edges[y][x];
            if (edge.overflow()) {
                edge.historyCost += 1.0;
                overflowEdges.push_back(&edge); 
            }
        }
    }
    for (int y = 0; y < graph_.height - 1; y++) {
        for (int x = 0; x < graph_.width; x++) {
            Edge& edge = graph_.v_edges[y][x];
            if (edge.overflow()) {
                edge.historyCost += 1.0;
                overflowEdges.push_back(&edge);
            }
        }
    }

    // sort overflowEdges by demand - capacity descending
    std::sort(overflowEdges.begin(), overflowEdges.end(), [](Edge* a, Edge* b) {
        return (a->demand - a->capacity) > (b->demand - b->capacity);
    });

    // Reroute overflowed nets
    std::unordered_set<int> reroutedNetsSet;
    std::vector<int> reroutedNets;
    for (auto& edge : overflowEdges) {
        reroutedNetsSet.insert(edge->netIds.begin(), edge->netIds.end());
    }
    reroutedNets.assign(reroutedNetsSet.begin(), reroutedNetsSet.end());
    std::shuffle(reroutedNets.begin(), reroutedNets.end(), rng_);
    for (auto& netId : reroutedNets) {
        Net& net = graph_.nets[netId];

        // Remove current path's demand
        for (auto& e : net.edges) {
            e->demand -= 1;
            e->netIds.erase(std::remove(e->netIds.begin(), e->netIds.end(), net.id), e->netIds.end());
        }
        net.edges.clear();
        net.path.clear();

        // Reroute the net
        std::vector<std::vector<simpleCell*>> cellGraph(graph_.height, std::vector<simpleCell*>(graph_.width, nullptr));
        nonoverflowSearch(net, cellGraph);
        tracePath(net, cellGraph);
        clearCellGraph(cellGraph);
    }
}

void printTemperatureMap(const std::vector<std::vector<double>>& temperature_map) {
    std::cout << "Temperature Map:\n";
    for (int y = 0; y < static_cast<int>(temperature_map.size()); ++y) {
        for (int x = 0; x < static_cast<int>(temperature_map[y].size()); ++x) {
            std::cout << temperature_map[y][x] << " ";
        }
        std::cout << "\n";
    }
}
std::vector<std::vector<double>> normalizeTemperatureMap(std::vector<std::vector<double>>& temperature_map) {
    if (temperature_map.empty() || temperature_map[0].empty()) {
        return {};
    }

    double minTemp = DBL_MAX;
    double maxTemp = -DBL_MAX;

    for (const auto& row : temperature_map) {
        for (double temp : row) {
            if (temp < minTemp) minTemp = temp;
            if (temp > maxTemp) maxTemp = temp;
        }
    }

    int height = static_cast<int>(temperature_map.size());
    int width = static_cast<int>(temperature_map[0].size());
    std::vector<std::vector<double>> tNorm_map(height, std::vector<double>(width, 0.0));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (maxTemp - minTemp == 0) {
                tNorm_map[y][x] = 0.0; // Avoid division by zero
            } else {
                tNorm_map[y][x] = (temperature_map[y][x] - minTemp) / (maxTemp - minTemp);
            }
        }
    }
    return tNorm_map;
}


void Router::run(Graph& graph, const thermalFiles& tFiles) {
    // Routing algorithm implementation goes here
    // This is a placeholder for the actual routing logic
    std::cout << "[Router] Initial Routing started." << std::endl;

    // Temp 
    // Thermal map
    std::vector<std::vector<double>> interconnect_power_map(graph.height, std::vector<double>(graph.width, 0.0));
    graph.temperature_map = hotspot_temperature_grid(tFiles, interconnect_power_map);
    if (graph.temperature_map.empty()) {
        std::cerr << "[Main] Thermal map generation failed.\n";
        return;
    }
    // printTemperatureMap(graph.temperature_map);
    graph.tNorm_map = normalizeTemperatureMap(graph.temperature_map);
    // printTemperatureMap(graph.tNorm_map);


    std::vector<int> netOrder(graph.nets.size()); // 以HPWL排序net的ID
    std::iota(netOrder.begin(), netOrder.end(), 0);


    int numNets = static_cast<int>(graph.nets.size());
    int counter = 0;
    for (auto& netId : netOrder) {
        Net& net = graph.nets[netId];
        // std::cout << "Routing net: " << net.name << " with ID: " << net.id << std::endl;
        std::vector<std::vector<cell*>> cellGraph(graph_.height, std::vector<cell*>(graph_.width, nullptr));
        aStarScearch(net, cellGraph);
        tracePath(net, cellGraph);
        clearCellGraph(cellGraph);

        if (counter % (numNets / 10 + 1) == 0) {
            // std::cout << "[Router] Initial Routing progress: " << (counter * 100) / numNets << "%\n";
            thermalFiles iter_tFiles = tFiles;
            iter_tFiles.grid_out_all_dir = "../output/output_temp_iter/grid_layers_" + std::to_string(counter*100/numNets/10) + "_percent";

            // 更新 thermal map
            interconnect_power_map = calWirePower(graph_, 0.000500, 0.000500);
            graph.temperature_map = hotspot_temperature_grid(iter_tFiles, interconnect_power_map);
            graph.tNorm_map = normalizeTemperatureMap(graph.temperature_map);

            std::string outputPath = "../output/output_wire_iter/output_" + std::to_string(counter*100/numNets/10) + "_percent.out";
            OutputWriter(outputPath, graph_);
        }
        counter++;
    }
    // 更新 thermal map
    interconnect_power_map = calWirePower(graph_, 0.000500, 0.000500);
    graph.temperature_map = hotspot_temperature_grid(tFiles, interconnect_power_map);
    graph.tNorm_map = normalizeTemperatureMap(graph.temperature_map);

    std::cout << "[Router] Initial Routing completed." << std::endl;
    int totalOverflow = getTotalOverflow(graph);
    std::cout << "[Router] Total Overflow after initial routing: " << totalOverflow << "\n";


    // Main Stage
    int iteration = 0, maxIterations = 150;
    while (totalOverflow > 0 && iteration < maxIterations) {
        std::cout << "[Router] Main Stage iteration " << iteration + 1 << "." << std::endl;
        MainStage(iteration);
        totalOverflow = getTotalOverflow(graph);
        std::cout << "[Router] Total Overflow after iteration " << iteration + 1 << ": " << totalOverflow << "\n";

        if (iteration % 10 == 9 || totalOverflow == 0) {
            // thermalFiles iter_tFiles = tFiles;
            // iter_tFiles.grid_out_all_dir = "../output/output_temp_iter/grid_layers_" + std::to_string(iteration + 1);

            // 更新 thermal map
            interconnect_power_map = calWirePower(graph_, 0.000500, 0.000500);
            graph.temperature_map = hotspot_temperature_grid(tFiles, interconnect_power_map);
            graph.tNorm_map = normalizeTemperatureMap(graph.temperature_map);

            // std::string outputPath = "../output/output_wire_iter/output_" + std::to_string(iteration + 1) + ".out";
            // OutputWriter(outputPath, graph_);
        }

        iteration++;
    }
    std::cout << "[Router] Main Stage completed."<< std::endl;

    // Refinement Stage
    if (totalOverflow != 0) {
        std::cout << "[Router] Refinement Stage started." << std::endl;
        iteration = 0; maxIterations = 50;
        while (totalOverflow > 0 && iteration < maxIterations) {
            std::cout << "[Router] Refinement Stage iteration " << iteration + 1 << "." << std::endl;
            RefinementStage();
            totalOverflow = getTotalOverflow(graph);
            std::cout << "[Router] Total Overflow after iteration " << iteration + 1 << ": " << totalOverflow << "\n";

            if (iteration % 10 == 9 || totalOverflow == 0) {
                // thermalFiles iter_tFiles = tFiles;
                // iter_tFiles.grid_out_all_dir = "../output/output_temp_iter/grid_layers_refine_" + std::to_string(iteration + 1);

                // 更新 thermal map
                interconnect_power_map = calWirePower(graph_, 0.000500, 0.000500);
                graph.temperature_map = hotspot_temperature_grid(tFiles, interconnect_power_map);
                graph.tNorm_map = normalizeTemperatureMap(graph.temperature_map);

                // std::string outputPath = "../output/output_wire_iter/output_refine_" + std::to_string(iteration + 1) + ".out";
                // OutputWriter(outputPath, graph_);
            }

            iteration++;
        }
        std::cout << "[Router] Refinement Stage completed."<< std::endl;
    }

    interconnect_power_map = calWirePower(graph_, 0.000500, 0.000500);
    graph_.temperature_map = hotspot_temperature_grid(tFiles, interconnect_power_map);
    graph_.tNorm_map = normalizeTemperatureMap(graph_.temperature_map);
    report_hot_nets(graph_, 0.05, /*exclude_endpoints=*/true);
    
}
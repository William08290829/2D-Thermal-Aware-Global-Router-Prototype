#include "Parser.hpp"


// 去掉字串前後空白
static std::string trim(const std::string &s) {
    size_t i = 0, j = s.size();
    while (i < j && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    while (j > i && std::isspace(static_cast<unsigned char>(s[j-1]))) --j;
    return s.substr(i, j - i);
}
// 有getline和trim功能，讀取下一行有意義的字串
static bool nextMeaningfulLine(std::istream &is, std::string &line) {
    while (std::getline(is, line)) {
        line = trim(line);
        if (line.empty()) continue;
        // if (line.size() >= 2 && line[0] == '/' && line[1] == '/') continue;
        return true;
    }
    return false;
}
static int calHPWL(const Net& net) {
    int minX = INT_MAX, minY = INT_MAX;
    int maxX = INT_MIN, maxY = INT_MIN;
    for (const auto& pin : net.pins) {
        if (pin.x < minX) minX = pin.x;
        if (pin.x > maxX) maxX = pin.x;
        if (pin.y < minY) minY = pin.y;
        if (pin.y > maxY) maxY = pin.y;
    }
    return (maxX - minX) + (maxY - minY);
}

bool Parser::parse(const std::string& inputFile, Graph& graph) {
    std::ifstream fin(inputFile);
    if (!fin.is_open()) {
        std::cerr << "[Parser] Cannot open input file: " << inputFile << "\n";
        return false;
    }

    std::string line;
    
    int W, H, capH, capV;
    std::string token;
    // Parse Grid
    if (!nextMeaningfulLine(fin, line)) {
        std::cerr << "[ERROR] Missing Grid line.\n";
        return false;
    }
    {
        std::istringstream iss(line);
        iss >> token;
        if (token != "Grid") {
            std::cerr << "[ERROR] Expect 'Grid', got '" << token << "'\n";
            return false;
        }
        if (!(iss >> W >> H)) {
            std::cerr << "[ERROR] Failed to read Grid width/height.\n";
            return false;
        }
        graph = Graph(W, H);
    }

    // Parse Capacity
    if (!nextMeaningfulLine(fin, line)) {
        std::cerr << "[ERROR] Missing Capacity line.\n";
        return false;
    }
    {
        std::istringstream iss(line);
        iss >> token;
        if (token != "Capacity") {
            std::cerr << "[ERROR] Missing Capacity line.\n";
            return false;
        }
        if (!(iss >> capH >> capV)) {
            std::cerr << "[ERROR] Failed to read Capacity values.\n";
            return false;
        }
    }

    // 設定所有 edge 的 capacity 和 demand 初始值
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W - 1; x++) {
            graph.h_edges[y][x].capacity = capH;
            graph.h_edges[y][x].demand = 0;
            graph.h_edges[y][x].netIds.clear();
            graph.h_edges[y][x].netIds.reserve(capH);
            graph.h_edges[y][x].historyCost = 0.0;
        }
    }
    for (int y = 0; y < H - 1; y++) {
        for (int x = 0; x < W; x++) {
            graph.v_edges[y][x].capacity = capV;
            graph.v_edges[y][x].demand = 0;
            graph.v_edges[y][x].netIds.clear();
            graph.v_edges[y][x].netIds.reserve(capV);
            graph.v_edges[y][x].historyCost = 0.0;
        }
    }

    // parse NumNets
    int numNets = 0;
    if (!nextMeaningfulLine(fin, line)) {
        std::cerr << "[ERROR] Missing NumNets line.\n";
        return false;
    }
    {
        std::istringstream iss(line);
        iss >> token;
        if (token != "NumNets") {
            std::cerr << "[ERROR] Expect 'NumNets', got '" << token << "'\n";
            return false;
        }
        if (!(iss >> numNets)) {
            std::cerr << "[ERROR] Failed to read NumNets value.\n";
            return false;
        }
    }
    graph.nets.clear();
    graph.nets.reserve(numNets);

    // read every net line
    for (int nid = 0; nid < numNets; nid++) {
        if (!nextMeaningfulLine(fin, line)) {
            std::cerr << "[ERROR] Missing Net line for net " << nid << ".\n";
            return false;
        }
        std::istringstream nss(line);
        nss >> token;
        if (token != "Net") {
            std::cerr << "[ERROR] Expect 'Net', got '" << token << "' when reading net " << nid << "\n";
            return false;
        }
        Net net;
        net.id = nid;
        int netPins = 0;
        nss >> net.name >> netPins;
        net.pins.reserve(netPins);

        // read every pin of this net
        for (int pid = 0; pid < netPins; pid++) {
            if (!nextMeaningfulLine(fin, line)) {
                std::cerr << "[ERROR] Unexpected EOF when reading Pin "
                          << pid << " of net " << net.name << "\n";
                return false;
            }
            std::istringstream pss(line);
            pss >> token;
            if (token != "Pin") {
                std::cerr << "[ERROR] Expect 'Pin', got '" << token
                          << "' when reading pin " << pid << " of net " << net.name << "\n";
                return false;
            }
            
            Pin pin;
            pss >> pin.name >> pin.x >> pin.y;
            net.pins.push_back(pin);
        }
        net.hpwl = calHPWL(net);
        graph.nets.push_back(net);
    }

    return true;
}


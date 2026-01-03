#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <iostream>
#include <climits> 
#include "../Structure/Structure.hpp"

class Parser {
public:
    static bool parse(const std::string& filename, Graph& graph);
};
    
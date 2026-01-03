#pragma once
#include <string>
#include "../Structure/Structure.hpp"

int calWL(const Net& net);
void writeSegments(std::ofstream& fout, const Net& net);
void OutputWriter(const std::string& outPath, const Graph& graph);
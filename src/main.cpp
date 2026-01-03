#include "Structure/Structure.hpp"
#include "Parser/ArgumentParser.hpp"
#include "Parser/Parser.hpp"
#include "Router/Router.hpp"
#include "HotSpot/temper.hpp"
#include "Timer/Timer.hpp"
#include "OutputWriter/OutputWriter.hpp"
#include <cfloat>
#include <iostream>
#include <random>


int main(int argc, char *argv[]) {
    Timer timer;
    timer.startTotalTimer();
    ArgumentParser argParser;
    if (!argParser.argparse(argc, argv)) {
        return 1;
    }

    std::cout << "-------------------------\n";
    std::cout << "Input File: " << argParser.inputFile << "\n";
    std::cout << "Output File: " << argParser.outputFile << "\n";
    std::cout << "LCF Path: " << argParser.lcf_path << "\n";
    std::cout << "Materials Path: " << argParser.materials_path << "\n";
    std::cout << "Silicon Ptrace Path: " << argParser.silicon_ptrace_path << "\n";
    std::cout << "Output Path: " << argParser.out_path << "\n";
    if (!argParser.grid_out_path.empty()) {
        std::cout << "Grid Output Path: " << argParser.grid_out_path << "\n";
    }
    if (!argParser.grid_out_all_dir.empty()) {
        std::cout << "Grid Output All Directory: " << argParser.grid_out_all_dir << "\n";
    }
    std::cout << "-------------------------\n";
    std::cout << std::endl;
    Graph graph;

    timer.startTimer("Parsing");
    if (!Parser::parse(argParser.inputFile, graph)) {
        std::cerr << "[Main] Parsing failed.\n";
        return 1;
    }
    std::cout << "[Main] Parsing succeeded.\n";
    timer.stopTimer("Parsing");

    // thermal files
    thermalFiles tFiles;
    tFiles.lcf_path = argParser.lcf_path;
    tFiles.materials_path = argParser.materials_path;
    tFiles.silicon_ptrace_path = argParser.silicon_ptrace_path;
    tFiles.out_path = argParser.out_path;
    tFiles.grid_out_path = argParser.grid_out_path;
    tFiles.grid_out_all_dir = argParser.grid_out_all_dir;

    // Routing
    timer.startTimer("Routing");
    Router router(graph);
    router.run(graph, tFiles);
    timer.stopTimer("Routing");

    // Output
    timer.startTimer("Output Writing");
    OutputWriter(argParser.outputFile, graph);
    timer.stopTimer("Output Writing");

    timer.stopTotalTimer();
    timer.printAllTimers();

    
    return 0;
} 

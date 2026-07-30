#include "ConfigManager.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>

ConfigManager* ConfigManager::instance = nullptr;

ConfigManager* ConfigManager::getInstance() {
    if (instance == nullptr) {
        instance = new ConfigManager();
    }
    return instance;
}

namespace {
    bool isPowerOfTwo(uint32_t v) {
        return v != 0 && (v & (v - 1)) == 0;
    }

    // Ensures memory parameters adhere to power-of-2 within bounds [2^6, 2^16] = [64, 65536]
    uint32_t clampToPowerOfTwo(uint32_t val, uint32_t lo = 64, uint32_t hi = 65536) {
        val = std::clamp(val, lo, hi);
        if (!isPowerOfTwo(val)) {
            uint32_t p = lo;
            while (p < val && p < hi) {
                p <<= 1;
            }
            val = p;
        }
        return val;
    }
}

void ConfigManager::initialize() {
    std::ifstream configFile("config.txt");

    if (!configFile.is_open()) {
        std::cerr << "Warning: config.txt not found. Generating default MO2 configuration...\n";

        std::ofstream newConfigFile("config.txt");
        if (newConfigFile.is_open()) {
            newConfigFile << "num-cpu " << numCPU << "\n";
            newConfigFile << "scheduler \"" << scheduler << "\"\n";
            newConfigFile << "quantum-cycles " << quantumCycles << "\n";
            newConfigFile << "batch-process-freq " << batchProcessFreq << "\n";
            newConfigFile << "min-ins " << minIns << "\n";
            newConfigFile << "max-ins " << maxIns << "\n";
            newConfigFile << "delays-per-exec " << delayPerExec << "\n";
            newConfigFile << "max-overall-mem " << maxOverallMem << "\n";
            newConfigFile << "mem-per-frame " << memPerFrame << "\n";
            newConfigFile << "min-mem-per-proc " << minMemPerProc << "\n";
            newConfigFile << "max-mem-per-proc " << maxMemPerProc << "\n";
            newConfigFile.close();
            std::cout << "Default config.txt successfully initialized\n";
        }
        else {
            std::cerr << "Error: Could not generate config.txt. Check directory permissions.\n";
        }

        return;
    }

    std::string line;
    while (std::getline(configFile, line)) {
        std::istringstream iss(line);

        if (std::string key; iss >> key) {
            if (key == "num-cpu") {
                uint32_t val; iss >> val;
                numCPU = std::clamp(val, 1u, 128u);
            }
            else if (key == "scheduler") {
                std::string value;
                iss >> value;
                value.erase(std::remove(value.begin(), value.end(), '\"'), value.end());
                if (value == "fcfs" || value == "rr") {
                    scheduler = value;
                }
                else {
                    scheduler = "rr";
                }
            }
            else if (key == "quantum-cycles") {
                uint32_t val; iss >> val;
                quantumCycles = std::max(1u, val);
            }
            else if (key == "batch-process-freq") {
                uint32_t val; iss >> val;
                batchProcessFreq = std::max(1u, val);
            }
            else if (key == "min-ins") {
                uint32_t val; iss >> val;
                minIns = std::max(1u, val);
            }
            else if (key == "max-ins") {
                uint32_t val; iss >> val;
                maxIns = std::max(1u, val);
            }
            else if (key == "delays-per-exec" || key == "delay-per-exec") {
                uint32_t val; iss >> val;
                delayPerExec = val;
            }
            else if (key == "max-overall-mem") {
                uint32_t val; iss >> val;
                maxOverallMem = clampToPowerOfTwo(val, 64, 65536);
            }
            else if (key == "mem-per-frame") {
                uint32_t val; iss >> val;
                memPerFrame = clampToPowerOfTwo(val, 64, 65536);
            }
            else if (key == "min-mem-per-proc") {
                uint32_t val; iss >> val;
                minMemPerProc = clampToPowerOfTwo(val, 64, 65536);
            }
            else if (key == "max-mem-per-proc") {
                uint32_t val; iss >> val;
                maxMemPerProc = clampToPowerOfTwo(val, 64, 65536);
            }
            else if (key == "mem-per-proc") {
                // Fallback for legacy MO1 config keys
                uint32_t val; iss >> val;
                minMemPerProc = clampToPowerOfTwo(val, 64, 65536);
                maxMemPerProc = minMemPerProc;
            }
        }
    }
    configFile.close();

    // Enforce relationship invariants
    maxIns = std::max(maxIns, minIns);
    memPerFrame = std::min(memPerFrame, maxOverallMem);
    maxMemPerProc = std::clamp(maxMemPerProc, minMemPerProc, maxOverallMem);
}
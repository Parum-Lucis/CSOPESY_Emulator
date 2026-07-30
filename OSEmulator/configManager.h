#pragma once
#include <string>
#include <cstdint>

class ConfigManager {
public:
    static ConfigManager* getInstance();

    void initialize();

    [[nodiscard]] uint32_t getNumCPU() const { return numCPU; }
    [[nodiscard]] std::string getScheduler() const { return scheduler; }
    [[nodiscard]] uint32_t getQuantumCycles() const { return quantumCycles; }
    [[nodiscard]] uint32_t getBatchProcessFreq() const { return batchProcessFreq; }
    [[nodiscard]] uint32_t getMinIns() const { return minIns; }
    [[nodiscard]] uint32_t getMaxIns() const { return maxIns; }
    [[nodiscard]] uint32_t getDelaysPerExec() const { return delayPerExec; }
    [[nodiscard]] uint32_t getDelayPerExec() const { return delayPerExec; } // Alias for backward compatibility

    [[nodiscard]] uint32_t getMaxOverallMem() const { return maxOverallMem; }
    [[nodiscard]] uint32_t getMemPerFrame() const { return memPerFrame; }
    [[nodiscard]] uint32_t getMinMemPerProc() const { return minMemPerProc; }
    [[nodiscard]] uint32_t getMaxMemPerProc() const { return maxMemPerProc; }
    [[nodiscard]] uint32_t getMemPerProc() const { return minMemPerProc; } // Alias for backward compatibility

private:
    ConfigManager() = default;

    static ConfigManager* instance;

    uint32_t numCPU = 4;
    std::string scheduler = "rr";
    uint32_t quantumCycles = 5;
    uint32_t batchProcessFreq = 1;
    uint32_t minIns = 1000;
    uint32_t maxIns = 2000;
    uint32_t delayPerExec = 0;

    // CSOPESY MO2 Memory Specs (Ranges: [2^6, 2^16] -> [64, 65536] bytes, power of 2)
    uint32_t maxOverallMem = 16384; // 2^14
    uint32_t memPerFrame = 64;      // 2^6 (Standard frame/page size)
    uint32_t minMemPerProc = 64;     // 2^6 (Minimum symbol table requirements)
    uint32_t maxMemPerProc = 4096;   // 2^12
};
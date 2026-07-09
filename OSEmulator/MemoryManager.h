#pragma once
#include <vector>
#include <memory>
#include <string>
#include <mutex>
#include "Process.h"
#include "ConfigManager.h"

struct MemoryBlock {
    size_t start;
    size_t size;
    std::shared_ptr<Process> process;
};

class MemoryManager {
public:
    static MemoryManager* getInstance();

    bool allocateMemory(std::shared_ptr<Process> process);
    void deallocateMemory(std::shared_ptr<Process> process);
    void generateDump(int quantumCycle);

private:
    MemoryManager();
    ~MemoryManager() = default;

    static MemoryManager* instance;
    std::mutex memMutex;

    size_t maxOverallMem;
    size_t memPerProc;

    std::vector<MemoryBlock> blocks;

    void mergeAdjacentFreeBlocks();
};
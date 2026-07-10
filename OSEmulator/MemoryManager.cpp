#include "MemoryManager.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <ctime>

MemoryManager* MemoryManager::instance = nullptr;

MemoryManager::MemoryManager() {
    auto* config = ConfigManager::getInstance();
    maxOverallMem = config->getMaxOverallMem();
    memPerProc = config->getMemPerProc();

    blocks.push_back({ 0, maxOverallMem, nullptr });
}

MemoryManager* MemoryManager::getInstance() {
    if (instance == nullptr) {
        instance = new MemoryManager();
    }
    return instance;
}

bool MemoryManager::allocateMemory(std::shared_ptr<Process> process) {
    std::lock_guard<std::mutex> lock(memMutex);

    size_t required = memPerProc;

    for (auto it = blocks.begin(); it != blocks.end(); ++it) {
        if (it->process == nullptr && it->size >= required) {
            if (it->size == required) {
                it->process = process;
            }
            else {
                MemoryBlock allocated{ it->start, required, process };
                it->start += required;
                it->size -= required;
                blocks.insert(it, allocated);
            }
            return true;
        }
    }

    return false;
}

void MemoryManager::deallocateMemory(std::shared_ptr<Process> process) {
    std::lock_guard<std::mutex> lock(memMutex);

    for (auto& block : blocks) {
        if (block.process == process) {
            block.process = nullptr;
            break;
        }
    }

    // mergeAdjacentFreeBlocks(); // commented out since it's not really first-fit anymore, but adds an anti-fragmentation approach
}

void MemoryManager::generateDump(int quantumCycle) {
    // Thread-safe lock to protect against multiple CPU cores writing simultaneously
    std::lock_guard<std::mutex> lock(memMutex);

    // 1. Generate standard compliant Timestamp
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#if defined(_MSC_VER) || defined(__MINGW32__)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream ts;
    ts << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");

    int numProcesses = 0;
    size_t totalExtFrag = 0;
    std::ostringstream asciiMap;

    asciiMap << "|";
    for (const auto& block : blocks) {
        if (block.process != nullptr) {
            numProcesses++;
            asciiMap << " P (Allocated: " << block.size << " KB) |";
        }
        else {
            totalExtFrag += block.size;
            asciiMap << " Free (" << block.size << " KB) |";
        }
    }

    std::string filename = "quantum_cycle_" + std::to_string(quantumCycle) + ".txt";
    std::ofstream outFile(filename);
    if (outFile.is_open()) {
        outFile << "Timestamp: " << ts.str() << "\n";
        outFile << "Number of processes in memory: " << numProcesses << "\n";
        outFile << "Total external fragmentation in KB: " << totalExtFrag << "\n";
        outFile << "----end---- = " << maxOverallMem << "\n\n";

        if (!blocks.empty()) {
            // Print the boundary limit line of the highest memory block
            outFile << (blocks.back().start + blocks.back().size) << "\n";

            // Iterate backwards through the memory blocks vector (top down)
            for (auto it = blocks.rbegin(); it != blocks.rend(); ++it) {
                if (it->process != nullptr) {
                    // NOTE: If your Process class uses a different method name 
                    // like getName(), swap out "P" + std::to_string(it->process->getPID()) here.
                    outFile << "P" << it->process->getPID() << "\n";
                }
                else {
                    // Empty blocks print a clean blank line space
                    outFile << "\n";
                }

                // Print the base boundary line of the current block
                if (it->start == 0) {
                    outFile << "----start---- = 0\n";
                }
                else {
                    outFile << it->start << "\n";
                }
            }
        }
        outFile.close();
    }
}

/**
void MemoryManager::mergeAdjacentFreeBlocks() {

    for (size_t i = 0; i + 1 < blocks.size(); ) {
        if (blocks[i].process == nullptr && blocks[i + 1].process == nullptr) {
            blocks[i].size += blocks[i + 1].size;
            blocks.erase(blocks.begin() + i + 1);
        }
        else {
            ++i;
        }
    }
}
**/
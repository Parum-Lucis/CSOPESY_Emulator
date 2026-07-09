#include "MemoryManager.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <algorithm>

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

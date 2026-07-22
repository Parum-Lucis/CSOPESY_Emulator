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
    

    maximumSize = config->getMaxOverallMem();
    currentAllocatedSize = 0;
    memoryAllocatorType = PAGING;

    // Initialize Paging specific variables
    pageSize = config->getMemPerProc(); // Assuming memPerProc acts as page size
    if (pageSize == 0) pageSize = 4096; // Fallback default

    numFrames = maximumSize / pageSize;
    freeFrames.resize(numFrames, true); // All frames start as free
    nextVirtualAddress = 0x1000; // Arbitrary starting point for dummy addresses
}

MemoryManager* MemoryManager::getInstance() {
    if (instance == nullptr) {
        instance = new MemoryManager();
    }
    return instance;
}

void* MemoryManager::allocate(size_t size) {
    std::lock_guard<std::mutex> lock(memMutex);

    size_t numPagesRequired = (size + pageSize - 1) / pageSize; // Ceiling division

    if (currentAllocatedSize + (numPagesRequired * pageSize) > maximumSize) {
        return nullptr;
    }

    std::vector<size_t> allocatedFrames;

    for (size_t i = 0; i < numFrames && allocatedFrames.size() < numPagesRequired; ++i) {
        if (freeFrames[i]) {
            freeFrames[i] = false; // Mark as allocated
            allocatedFrames.push_back(i);
        }
    }

    if (allocatedFrames.size() < numPagesRequired) {
        // Edge case fallback (shouldn't happen due to size check, but safe)
        for (size_t frame : allocatedFrames) freeFrames[frame] = true;
        return nullptr;
    }

    currentAllocatedSize += (numPagesRequired * pageSize);

    // Generate a simulated virtual pointer and map it to physical frames
    void* ptr = reinterpret_cast<void*>(nextVirtualAddress);
    nextVirtualAddress += 0x1000; // Increment for next unique ID

    pageTable[ptr] = allocatedFrames;

    return ptr;
}

void MemoryManager::deallocate(void* ptr) {
    std::lock_guard<std::mutex> lock(memMutex);

    auto it = pageTable.find(ptr);
    if (it != pageTable.end()) {
        const auto& frames = it->second;

        // Free the physical frames
        for (size_t frameIndex : frames) {
            freeFrames[frameIndex] = true;
        }

        currentAllocatedSize -= (frames.size() * pageSize);
        pageTable.erase(it);
    }
}

String MemoryManager::visualizeMemory() {
    std::lock_guard<std::mutex> lock(memMutex);
    std::ostringstream asciiMap;
    asciiMap << "|";

    for (size_t i = 0; i < numFrames; ++i) {
        if (freeFrames[i]) {
            asciiMap << " Free Frame (" << pageSize << " KB) |";
        }
        else {
            asciiMap << " Used Frame (" << pageSize << " KB) |";
        }
    }
    return asciiMap.str();
}
void MemoryManager::generateDump(int quantumCycle) {
    std::string filename = "quantum_cycle_" + std::to_string(quantumCycle) + ".txt";
    std::ofstream outFile(filename);

    if (outFile.is_open()) {
        auto now = std::chrono::system_clock::now();
        auto t = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
#if defined(_MSC_VER) || defined(__MINGW32__)
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        outFile << "Timestamp: " << std::put_time(&tm, "%Y-%m-%d %H:%M:%S") << "\n";
        outFile << "Total frames: " << numFrames << "\n";
        outFile << "Used Memory: " << currentAllocatedSize << " / " << maximumSize << "\n";
        outFile << "External fragmentation: 0 KB (Eliminated via Paging)\n";
        outFile << "----end---- = " << maximumSize << "\n\n";

        // Dump visual representation
        outFile << visualizeMemory() << "\n";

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
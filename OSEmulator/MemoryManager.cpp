#include "MemoryManager.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <ctime>

MemoryManager* MemoryManager::instance = nullptr;

MemoryManager::MemoryManager()
    : clockTicks(0), pagedInCount(0), pagedOutCount(0) {
    initialize();
}

MemoryManager* MemoryManager::getInstance() {
    if (instance == nullptr) {
        instance = new MemoryManager();
    }
    return instance;
}

void MemoryManager::initialize() {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    auto* config = ConfigManager::getInstance();

    maxOverallMem = config->getMaxOverallMem();
    memPerFrame = config->getMemPerFrame();
    minMemPerProc = config->getMinMemPerProc();
    maxMemPerProc = config->getMaxMemPerProc();

    if (memPerFrame == 0) memPerFrame = 64;
    if (maxOverallMem == 0) maxOverallMem = 16384;

    numFrames = maxOverallMem / memPerFrame;
    physicalMemory.clear();
    physicalMemory.resize(numFrames);

    for (size_t i = 0; i < numFrames; ++i) {
        physicalMemory[i].frameId = static_cast<int>(i);
        physicalMemory[i].isFree = true;
        physicalMemory[i].pid = -1;
        physicalMemory[i].pageNum = 0;
        physicalMemory[i].lastAccessTime = 0;
        physicalMemory[i].data.assign(memPerFrame, 0);
    }

    pageTables.clear();
    virtualBackingStore.clear();
    processMemorySizes.clear();
    clockTicks = 0;
    pagedInCount = 0;
    pagedOutCount = 0;

    std::ofstream bsFile("csopesy-backing-store.txt", std::ios::trunc);
    if (bsFile.is_open()) {
        bsFile << "=== CSOPESY BACKING STORE ===\n";
        bsFile.close();
    }
}

bool MemoryManager::isPowerOfTwoAndInBounds(size_t size) const {
    if (size < 64 || size > 65536) return false;
    return (size & (size - 1)) == 0;
}

bool MemoryManager::allocateMemory(std::shared_ptr<Process> process, size_t requestedSize) {
    std::lock_guard<std::recursive_mutex> lock(memMutex);

    if (requestedSize == 0) {
        requestedSize = ConfigManager::getInstance()->getMinMemPerProc();
    }

    if (!isPowerOfTwoAndInBounds(requestedSize)) {
        return false;
    }

    int pid = process->getPID();
    processMemorySizes[pid] = requestedSize;

    int numPages = static_cast<int>((requestedSize + memPerFrame - 1) / memPerFrame);
    pageTables[pid].assign(numPages, PageTableEntry{ false, -1 });

    for (int page = 0; page < numPages; ++page) {
        virtualBackingStore[pid][page].assign(memPerFrame, 0);
    }

    // Demand Paging: Load initial Page 0 into physical RAM
    if (numPages > 0) {
        handlePageFault(pid, 0);
    }

    updateBackingStoreFile();
    return true;
}

void MemoryManager::deallocateMemory(std::shared_ptr<Process> process) {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    int pid = process->getPID();

    for (auto& frame : physicalMemory) {
        if (!frame.isFree && frame.pid == pid) {
            frame.isFree = true;
            frame.pid = -1;
            frame.pageNum = 0;
            std::fill(frame.data.begin(), frame.data.end(), 0);
        }
    }

    pageTables.erase(pid);
    virtualBackingStore.erase(pid);
    processMemorySizes.erase(pid);

    updateBackingStoreFile();
}

bool MemoryManager::readByte(int pid, size_t virtualAddr, uint8_t& outByte, size_t& faultAddress) {
    auto sizeIt = processMemorySizes.find(pid);
    if (sizeIt == processMemorySizes.end() || virtualAddr >= sizeIt->second) {
        faultAddress = virtualAddr;
        return false;
    }

    size_t pageNum = virtualAddr / memPerFrame;
    size_t offset = virtualAddr % memPerFrame;

    if (!pageTables[pid][pageNum].valid) {
        handlePageFault(pid, pageNum);
    }

    int frameIndex = pageTables[pid][pageNum].frameNum;
    if (frameIndex < 0 || frameIndex >= static_cast<int>(physicalMemory.size())) {
        faultAddress = virtualAddr;
        return false;
    }

    physicalMemory[frameIndex].lastAccessTime = ++clockTicks;
    outByte = physicalMemory[frameIndex].data[offset];

    return true;
}

bool MemoryManager::writeByte(int pid, size_t virtualAddr, uint8_t byte, size_t& faultAddress) {
    auto sizeIt = processMemorySizes.find(pid);
    if (sizeIt == processMemorySizes.end() || virtualAddr >= sizeIt->second) {
        faultAddress = virtualAddr;
        return false;
    }

    size_t pageNum = virtualAddr / memPerFrame;
    size_t offset = virtualAddr % memPerFrame;

    if (!pageTables[pid][pageNum].valid) {
        handlePageFault(pid, pageNum);
    }

    int frameIndex = pageTables[pid][pageNum].frameNum;
    if (frameIndex < 0 || frameIndex >= static_cast<int>(physicalMemory.size())) {
        faultAddress = virtualAddr;
        return false;
    }

    physicalMemory[frameIndex].lastAccessTime = ++clockTicks;
    physicalMemory[frameIndex].data[offset] = byte;

    return true;
}

bool MemoryManager::readMemory(int pid, size_t virtualAddr, uint16_t& outValue, size_t& faultAddress) {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    uint8_t highByte = 0, lowByte = 0;

    if (!readByte(pid, virtualAddr, highByte, faultAddress)) return false;
    if (!readByte(pid, virtualAddr + 1, lowByte, faultAddress)) return false;

    outValue = (static_cast<uint16_t>(highByte) << 8) | lowByte;
    return true;
}

bool MemoryManager::writeMemory(int pid, size_t virtualAddr, uint16_t value, size_t& faultAddress) {
    std::lock_guard<std::recursive_mutex> lock(memMutex);

    uint8_t highByte = static_cast<uint8_t>((value >> 8) & 0xFF);
    uint8_t lowByte = static_cast<uint8_t>(value & 0xFF);

    if (!writeByte(pid, virtualAddr, highByte, faultAddress)) return false;
    if (!writeByte(pid, virtualAddr + 1, lowByte, faultAddress)) return false;

    return true;
}

void MemoryManager::handlePageFault(int pid, size_t pageNum) {
    std::lock_guard<std::recursive_mutex> lock(memMutex);

    auto pageTableIt = pageTables.find(pid);
    if (pageTableIt == pageTables.end() || pageNum >= pageTableIt->second.size()) {
        return;
    }

    if (pageTableIt->second[pageNum].valid) {
        return;
    }

    int frameIndex = findFreeFrame();

    if (frameIndex == -1) {
        frameIndex = selectLRUFrame();
        if (frameIndex == -1) return;

        int evictedPid = physicalMemory[frameIndex].pid;
        size_t evictedPage = physicalMemory[frameIndex].pageNum;

        auto evictedPtIt = pageTables.find(evictedPid);
        if (evictedPtIt != pageTables.end() && evictedPage < evictedPtIt->second.size()) {
            virtualBackingStore[evictedPid][evictedPage] = physicalMemory[frameIndex].data;
            evictedPtIt->second[evictedPage].valid = false;
            evictedPtIt->second[evictedPage].frameNum = -1;
            pagedOutCount++;
        }
    }

    physicalMemory[frameIndex].isFree = false;
    physicalMemory[frameIndex].pid = pid;
    physicalMemory[frameIndex].pageNum = pageNum;

    auto& processStore = virtualBackingStore[pid];
    if (processStore.find(pageNum) != processStore.end()) {
        physicalMemory[frameIndex].data = processStore[pageNum];
    }
    else {
        physicalMemory[frameIndex].data.assign(memPerFrame, 0);
    }

    physicalMemory[frameIndex].lastAccessTime = ++clockTicks;

    pageTables[pid][pageNum].valid = true;
    pageTables[pid][pageNum].frameNum = frameIndex;

    pagedInCount++;
    updateBackingStoreFile();
}

int MemoryManager::findFreeFrame() const {
    for (size_t i = 0; i < physicalMemory.size(); ++i) {
        if (physicalMemory[i].isFree) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int MemoryManager::selectLRUFrame() const {
    if (physicalMemory.empty()) return -1;

    int lruIndex = 0;
    uint64_t oldestTime = physicalMemory[0].lastAccessTime;

    for (size_t i = 1; i < physicalMemory.size(); ++i) {
        if (physicalMemory[i].lastAccessTime < oldestTime) {
            oldestTime = physicalMemory[i].lastAccessTime;
            lruIndex = static_cast<int>(i);
        }
    }
    return lruIndex;
}

size_t MemoryManager::getUsedMemory() const {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    size_t used = 0;
    for (const auto& frame : physicalMemory) {
        if (!frame.isFree) used += memPerFrame;
    }
    return used;
}

size_t MemoryManager::getFreeMemory() const {
    return maxOverallMem - getUsedMemory();
}

uint64_t MemoryManager::getPagedInCount() const {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    return pagedInCount;
}

uint64_t MemoryManager::getPagedOutCount() const {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    return pagedOutCount;
}

size_t MemoryManager::getProcessPhysicalMemorySize(int pid) const {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    size_t bytes = 0;
    auto it = pageTables.find(pid);
    if (it != pageTables.end()) {
        for (const auto& entry : it->second) {
            if (entry.valid) {
                bytes += memPerFrame;
            }
        }
    }
    return bytes;
}

size_t MemoryManager::getProcessVirtualMemorySize(int pid) const {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    auto it = processMemorySizes.find(pid);
    if (it != processMemorySizes.end()) {
        return it->second;
    }
    return 0;
}

std::vector<int> MemoryManager::getActiveProcessIDs() const {
    std::lock_guard<std::recursive_mutex> lock(memMutex);
    std::vector<int> pids;
    for (const auto& pair : processMemorySizes) {
        pids.push_back(pair.first);
    }
    return pids;
}

void MemoryManager::updateBackingStoreFile() {
    std::ofstream bsFile("csopesy-backing-store.txt", std::ios::trunc);
    if (!bsFile.is_open()) return;

    bsFile << "========================================\n";
    bsFile << "      CSOPESY BACKING STORE SUMMARY     \n";
    bsFile << "========================================\n\n";

    for (const auto& procPair : virtualBackingStore) {
        int pid = procPair.first;
        bsFile << "Process PID: " << pid << "\n";
        for (const auto& pagePair : procPair.second) {
            size_t pageNum = pagePair.first;
            bsFile << "  Page " << std::setw(2) << pageNum << ": [";
            for (size_t b = 0; b < pagePair.second.size(); ++b) {
                bsFile << std::hex << std::setw(2) << std::setfill('0')
                    << static_cast<int>(pagePair.second[b]);
                if (b + 1 < pagePair.second.size()) bsFile << " ";
            }
            bsFile << std::dec << std::setfill(' ') << "]\n";
        }
        bsFile << "----------------------------------------\n";
    }
    bsFile.close();
}

void MemoryManager::generateDump(int quantumCycle) {
    std::lock_guard<std::recursive_mutex> lock(memMutex);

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

    std::string filename = "quantum_cycle_" + std::to_string(quantumCycle) + ".txt";
    std::ofstream outFile(filename);
    if (!outFile.is_open()) return;

    size_t usedMem = 0;
    int activeFrames = 0;
    for (const auto& frame : physicalMemory) {
        if (!frame.isFree) {
            usedMem += memPerFrame;
            activeFrames++;
        }
    }

    outFile << "Timestamp: " << ts.str() << "\n";
    outFile << "Number of active frames in RAM: " << activeFrames << " / " << numFrames << "\n";
    outFile << "Total memory used: " << usedMem << " / " << maxOverallMem << " bytes\n";
    outFile << "----end---- = " << maxOverallMem << "\n\n";

    size_t currAddress = maxOverallMem;
    for (auto it = physicalMemory.rbegin(); it != physicalMemory.rend(); ++it) {
        currAddress -= memPerFrame;
        if (!it->isFree) {
            outFile << "P" << it->pid << " (Page " << it->pageNum << ")\n";
        }
        else {
            outFile << "\n";
        }

        if (currAddress == 0) {
            outFile << "----start---- = 0\n";
        }
        else {
            outFile << currAddress << "\n";
        }
    }
    outFile.close();
}
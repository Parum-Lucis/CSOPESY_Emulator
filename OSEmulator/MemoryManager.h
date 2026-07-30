#pragma once
#include <vector>
#include <memory>
#include <string>
#include <mutex>
#include <unordered_map>
#include <cstdint>
#include "Process.h"
#include "ConfigManager.h"

struct PageTableEntry {
    bool valid = false;      // True if page is loaded in physical memory
    int frameNum = -1;       // Frame index in physical memory
};

struct Frame {
    int frameId = -1;
    bool isFree = true;
    int pid = -1;            // Process ID owning this page
    size_t pageNum = 0;      // Virtual page index of owner process
    uint64_t lastAccessTime = 0; // Timestamp for LRU replacement
    std::vector<uint8_t> data;   // Byte storage inside frame
};

class MemoryManager {
public:
    static MemoryManager* getInstance();

    // System lifecycle & initialization
    void initialize();

    // Process memory management
    bool allocateMemory(std::shared_ptr<Process> process, size_t requestedSize = 0);
    void deallocateMemory(std::shared_ptr<Process> process);

    // Simulated Memory Instructions (uint16 big-endian read/write)
    bool readMemory(int pid, size_t virtualAddr, uint16_t& outValue, size_t& faultAddress);
    bool writeMemory(int pid, size_t virtualAddr, uint16_t value, size_t& faultAddress);

    // Telemetry and statistics for process-smi and vmstat
    size_t getTotalMemory() const { return maxOverallMem; }
    size_t getUsedMemory() const;
    size_t getFreeMemory() const;
    uint64_t getPagedInCount() const;
    uint64_t getPagedOutCount() const;

    size_t getProcessPhysicalMemorySize(int pid) const;
    size_t getProcessVirtualMemorySize(int pid) const;
    size_t getProcessMemorySize(int pid) const { return getProcessVirtualMemorySize(pid); }

    std::vector<int> getActiveProcessIDs() const;

    // Visualizers and memory dump output
    void generateDump(int quantumCycle);
    void updateBackingStoreFile();

private:
    MemoryManager();
    ~MemoryManager() = default;

    static MemoryManager* instance;
    mutable std::recursive_mutex memMutex;

    // Configuration parameters
    size_t maxOverallMem;
    size_t memPerFrame;
    size_t minMemPerProc;
    size_t maxMemPerProc;
    size_t numFrames;

    // Global simulation clock tick counter
    uint64_t clockTicks;

    // Page fault counters for vmstat
    uint64_t pagedInCount = 0;
    uint64_t pagedOutCount = 0;

    // Memory structures
    std::vector<Frame> physicalMemory;

    // Virtual Memory Maps (PID -> Page Table / Backing Store Data / Process Memory Size)
    std::unordered_map<int, std::vector<PageTableEntry>> pageTables;
    std::unordered_map<int, std::unordered_map<size_t, std::vector<uint8_t>>> virtualBackingStore;
    std::unordered_map<int, size_t> processMemorySizes;

    // Internal helpers
    bool isPowerOfTwoAndInBounds(size_t size) const;
    void handlePageFault(int pid, size_t pageNum);
    int findFreeFrame() const;
    int selectLRUFrame() const;

    bool readByte(int pid, size_t virtualAddr, uint8_t& outByte, size_t& faultAddress);
    bool writeByte(int pid, size_t virtualAddr, uint8_t byte, size_t& faultAddress);
};
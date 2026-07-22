#pragma once
#include <vector>
#include <memory>
#include <string>
#include <mutex>
#include "Process.h"
#include "ConfigManager.h"
typedef std::string String;
class IMemoryAllocator
{
public:
    enum MemoryAllocatorType
    {
        FLAT_MEMORY_ALLOCATOR,
        PAGING,
    };
    virtual void* allocate(size_t size) = 0;
    virtual void deallocate(void* ptr) = 0;
    virtual String visualizeMemory() = 0;

protected:
    MemoryAllocatorType memoryAllocatorType;
    struct MemoryBlock {
        size_t start;
        size_t size;

        bool operator<(const MemoryBlock& other) const {
            return start < other.start;
        }
    };

    size_t maximumSize;
    size_t currentAllocatedSize;
};

struct MemoryBlock {
    size_t start;
    size_t size;
    std::shared_ptr<Process> process;
};

class MemoryManager : public IMemoryAllocator {
public:
    static MemoryManager* getInstance();

    // Interface Overrides
    void* allocate(size_t size) override;
    void deallocate(void* ptr) override;
    String visualizeMemory() override;
    void generateDump(int quantumCycle);

private:
    MemoryManager();
    ~MemoryManager() = default;

    static MemoryManager* instance;
    std::mutex memMutex;

    size_t pageSize;
    size_t numFrames;
    std::vector<bool> freeFrames;

    std::unordered_map<void*, std::vector<size_t>> pageTable;

    std::unordered_map<int, void*> processAllocationMap;

    size_t nextVirtualAddress;
};
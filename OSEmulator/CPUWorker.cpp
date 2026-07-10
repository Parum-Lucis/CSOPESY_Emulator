#include "CPUWorker.h"
#include "ProcessScheduler.h"
#include "ConfigManager.h"
#include "MemoryManager.h"
#include <iostream>

CPU::CPU(int id) : coreID(id), currentProcess(nullptr), isRunning(false) {}

CPU::~CPU() {
    stop();
}

void CPU::start() {
    isRunning = true;
    workerThread = std::thread(&CPU::runWorkerLoop, this);
}

void CPU::stop() {
    isRunning = false;
    if (workerThread.joinable()) {
        workerThread.join();
    }
}

void CPU::runWorkerLoop() {
    std::string schedulerAlgo = ConfigManager::getInstance()->getScheduler();
    uint32_t timeQuantum = ConfigManager::getInstance()->getQuantumCycles();

    // Local cycle tracker for this specific CPU core
    int cycleCount = 0;

    while (isRunning) {
        currentProcess = ProcessScheduler::getInstance()->fetchNextProcess();

        if (currentProcess != nullptr) {

            // --- memory admission check ---
            if (!currentProcess->hasMemoryAllocated()) {
                bool allocated = MemoryManager::getInstance()->allocateMemory(currentProcess);

                if (!allocated) {
                    // Memory full: no backing store, process goes to the
                    // TAIL of the ready queue and is NOT run this cycle.
                    ProcessScheduler::getInstance()->requeueProcess(currentProcess);
                    currentProcess = nullptr;
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    continue;
                }

                currentProcess->setMemoryAllocated(true);
            }

            currentProcess->setState(ProcessState::RUNNING);
            currentProcess->setCoreAssigned(this->coreID);

            if (schedulerAlgo == "fcfs") {
                while (currentProcess->getState() != ProcessState::FINISHED) {
                    currentProcess->executeNextInstruction();
                    cycleCount++;

                    // --- NEW: Trigger memory dump for this execution cycle ---
                    MemoryManager::getInstance()->generateDump(cycleCount);

                    if (currentProcess->getState() == ProcessState::WAITING) {
                        ProcessScheduler::getInstance()->moveToWaitQueue(currentProcess);
                        break;
                    }
                    applyDelay();
                }

                // release memory only on FINISH
                if (currentProcess->getState() == ProcessState::FINISHED) {
                    MemoryManager::getInstance()->deallocateMemory(currentProcess);
                }
                currentProcess = nullptr;
            }

            else if (schedulerAlgo == "rr") {
                bool wentToSleep = false;
                for (uint32_t i = 0; i < timeQuantum; ++i) {
                    if (currentProcess->getState() == ProcessState::FINISHED) {
                        break;
                    }
                    currentProcess->executeNextInstruction();
                    cycleCount++;

                    // --- NEW: Trigger memory dump for this execution cycle ---
                    MemoryManager::getInstance()->generateDump(cycleCount);

                    if (currentProcess->getState() == ProcessState::WAITING) {
                        ProcessScheduler::getInstance()->moveToWaitQueue(currentProcess);
                        wentToSleep = true;
                        break;
                    }
                    applyDelay();
                }

                if (!wentToSleep) {
                    if (currentProcess->getState() == ProcessState::FINISHED) {
                        // release memory only on FINISH
                        MemoryManager::getInstance()->deallocateMemory(currentProcess);
                        currentProcess = nullptr;
                    }
                    else {
                        // Quantum expired but process isn't done —
                        // requeue WITHOUT releasing memory (spec 3:
                        // it stays in memory until it finishes).
                        currentProcess->setState(ProcessState::READY);
                        ProcessScheduler::getInstance()->requeueProcess(currentProcess);
                        currentProcess = nullptr;
                    }
                }
                else {
                    // Went to sleep (WAITING) — also keeps its memory,
                    // it hasn't finished.
                    currentProcess = nullptr;
                }
            }

        }
        else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void CPU::applyDelay() {
    uint32_t delayCycles = ConfigManager::getInstance()->getDelayPerExec();

    if (delayCycles > 0) {
        volatile uint32_t dummyCounter = 0;
        for (uint32_t i = 0; i < delayCycles * 1000; ++i) {
            dummyCounter++;
        }
    }
}
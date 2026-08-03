#include "MainMenuConsole.h"
#include "configManager.h" 
#include "ProcessScheduler.h"
#include "ConsoleManager.h"
#include "ProcessConsole.h"
#include "MemoryManager.h"
#include "CommandParser.h"
#include <iostream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <windows.h>
#include <conio.h>
#include <algorithm>

#undef min
#undef max

MainMenuConsole::MainMenuConsole() : running(true), initialized(false), currentInput("") {
    showCursor(false);
    system("cls");
    printHeader();
}

MainMenuConsole::~MainMenuConsole() {
    showCursor(true);
    std::cout << "\n\nExiting Main Menu Console...\n";
}

void MainMenuConsole::printHeader() const {
    std::cout << "=== QUATTRO OS Emulator Main Menu ===\n";
    std::cout << "=====================================\n";
    std::cout << "Type 'initialize' to setup the system.\n\n";
}

bool MainMenuConsole::isRunning() const {
    return running;
}

void MainMenuConsole::processInput() {
    if (_kbhit()) {
        char ch = _getch();
        if (ch == '\r') {
            std::string cleanPrompt = "[" + getCurrentDateTime() + "] > " + currentInput;
            std::cout << "\r" << std::left << std::setw(consoleWidth - 1) << cleanPrompt;

            if (currentInput == "exit") {
                ProcessScheduler::getInstance()->stop();
                running = false;
                ProcessScheduler::getInstance()->shutdownSystem();
                std::cout << "\n";
            }
            else if (!currentInput.empty()) {
                std::string responseStr = "Command not recognized.";

                if (currentInput == "clear" || currentInput == "cls") {
                    system("cls");
                    printHeader();
                    responseStr = "";
                }
                else if (currentInput == "initialize") {
                    if (!initialized) {
                        ConfigManager::getInstance()->initialize();
                        initialized = true;

                        // Fire up CPUs and Wait Queue manager
                        ProcessScheduler::getInstance()->initializeSystem();

                        std::stringstream ss;
                        ss << "Command Recognized: initialize\n";
                        ss << "=> System initialized successfully.\n\n";
                        ss << "--- Loaded Configuration ---\n";
                        ss << "num-cpu: " << ConfigManager::getInstance()->getNumCPU() << "\n";
                        ss << "scheduler: " << ConfigManager::getInstance()->getScheduler() << "\n";
                        ss << "quantum-cycles: " << ConfigManager::getInstance()->getQuantumCycles() << "\n";
                        ss << "batch-process-freq: " << ConfigManager::getInstance()->getBatchProcessFreq() << "\n";
                        ss << "min-ins: " << ConfigManager::getInstance()->getMinIns() << "\n";
                        ss << "max-ins: " << ConfigManager::getInstance()->getMaxIns() << "\n";
                        ss << "delay-per-exec: " << ConfigManager::getInstance()->getDelayPerExec() << "\n";
                        ss << "max-overall-mem: " << ConfigManager::getInstance()->getMaxOverallMem() << "\n";
                        ss << "mem-per-frame: " << ConfigManager::getInstance()->getMemPerFrame() << "\n";
                        ss << "mem-per-proc: " << ConfigManager::getInstance()->getMemPerProc() << "\n";

                        responseStr = ss.str();
                    }
                    else {
                        responseStr = "System is already initialized.";
                    }
                }
                else if (!initialized) {
                    responseStr = "Error: System not initialized. Please run 'initialize' first.";
                }
                else {
                    if (currentInput == "scheduler-start") {
                        if (ProcessScheduler::getInstance()->isGeneratorRunning()) {
                            responseStr = "Command Recognized: scheduler-start\n=> Error: CPU Scheduler is already running.";
                        }
                        else {
                            ProcessScheduler::getInstance()->start();
                            std::this_thread::sleep_for(std::chrono::milliseconds(50));

                            std::stringstream ss;
                            ss << "Command Recognized: scheduler-start\n";
                            ss << "=> CPU Scheduler and dummy process generation started.\n";

                            auto first = ProcessScheduler::getInstance()->getFirstProcess();
                            if (first) {
                                ss << "\n--- First Process Configuration ---\n";
                                ss << "Process Name: " << first->getName() << "\n";
                                ss << "PID: " << first->getPID() << "\n";
                                ss << "State: " << Process::stateToString(first->getState()) << "\n";
                                ss << "Total Lines: " << first->getTotalLines() << "\n";
                            }
                            else {
                                ss << "\n[Warning: Thread has not initialized the first process yet.]\n";
                            }

                            responseStr = ss.str();
                        }
                    }
                    else if (currentInput == "scheduler-stop") {
                        if (!ProcessScheduler::getInstance()->isGeneratorRunning()) {
                            responseStr = "Command Recognized: scheduler-stop\n=> Error: CPU Scheduler is not currently running.";
                        }
                        else {
                            ProcessScheduler::getInstance()->stop();

                            std::stringstream ss;
                            ss << "Command Recognized: scheduler-stop\n";
                            ss << "=> CPU Scheduler dummy process generation stopped.\n";

                            auto latest = ProcessScheduler::getInstance()->getLatestProcess();
                            size_t qSize = ProcessScheduler::getInstance()->getReadyQueueSize();
                            size_t wSize = ProcessScheduler::getInstance()->getWaitQueueSize();

                            ss << "\n--- Scheduler Status ---\n";
                            if (latest) {
                                ss << "Latest Process Generated: " << latest->getName() << "\n";
                                ss << "Latest PID: " << latest->getPID() << "\n";
                                ss << "State: " << Process::stateToString(latest->getState()) << "\n";
                                ss << "Total Lines: " << latest->getTotalLines() << "\n";
                            }
                            else {
                                ss << "Latest Process Generated: None\n";
                            }
                            ss << "Current Ready Queue Size: " << qSize << "\n";
                            ss << "Current Wait Queue Size: " << wSize << "\n";

                            responseStr = ss.str();
                        }
                    }
                    else if (currentInput == "report-util" || currentInput == "screen -ls") {
                        auto scheduler = ProcessScheduler::getInstance();

                        size_t coresTotal = ConfigManager::getInstance()->getNumCPU();
                        size_t coresUsed = scheduler->getCoresUsed();
                        size_t coresAvailable = coresTotal - coresUsed;
                        double cpuUtil = coresTotal > 0 ? (static_cast<double>(coresUsed) / coresTotal) * 100.0 : 0.0;

                        std::stringstream ss;
                        ss << "CPU Utilization: " << std::fixed << std::setprecision(0) << cpuUtil << "%\n";
                        ss << "Cores used: " << coresUsed << "\n";
                        ss << "Cores available: " << coresAvailable << "\n";
                        ss << "----------------------------------------------\n";

                        auto allProcesses = scheduler->getAllProcesses();
                        int runningCount = 0;
                        int finishedCount = 0;
                        std::stringstream runningStream;
                        std::stringstream finishedStream;

                        runningStream << "Running Processes:\n";
                        finishedStream << "Finished Processes:\n";

                        for (const auto& p : allProcesses) {
                            if (p->getState() == ProcessState::RUNNING) {
                                runningStream << std::left << std::setw(6) << p->getName() << "   "
                                    << p->getCreationTime() << "   Core: " << std::right
                                    << std::setw(2) << p->getCoreAssigned() << "   "
                                    << std::right << std::setw(5) << p->getCurrentLine() << " / "
                                    << std::right << std::setw(5) << p->getTotalLines() << "\n";
                                runningCount++;
                            }
                            else if (p->getState() == ProcessState::FINISHED) {
                                finishedStream << std::left << std::setw(6) << p->getName() << "   "
                                    << p->getCreationTime() << "   Finished" << "   "
                                    << std::right << std::setw(5) << p->getCurrentLine() << " / "
                                    << std::right << std::setw(5) << p->getTotalLines() << "\n";
                                finishedCount++;
                            }
                        }

                        if (runningCount == 0) runningStream << "No running processes.\n";
                        if (finishedCount == 0) finishedStream << "No finished processes.\n";

                        ss << runningStream.str() << "\n" << finishedStream.str();
                        ss << "----------------------------------------------\n";

                        if (currentInput == "screen -ls") {
                            responseStr = "Command Recognized: screen -ls\n\n" + ss.str();
                        }
                        else {
                            std::ofstream logFile("csopesy-log.txt", std::ios::out);
                            if (logFile.is_open()) {
                                logFile << ss.str();
                                logFile.close();
                                responseStr = "Command Recognized: report-util\n=> Report saved to csopesy-log.txt.";
                            }
                            else {
                                responseStr = "Command Recognized: report-util\n=> Error: Could not open csopesy-log.txt for writing.";
                            }
                        }
                    }
                    else if (currentInput.length() >= 10 && currentInput.substr(0, 10) == "screen -s ") {
                        std::string processName = currentInput.substr(10);
                        size_t first = processName.find_first_not_of(" \n\r\t");

                        if (first == std::string::npos) {
                            responseStr = "Error: Process name cannot be empty.";
                        }
                        else {
                            size_t last = processName.find_last_not_of(" \n\r\t");
                            processName = processName.substr(first, (last - first + 1));

                            bool success = ProcessScheduler::getInstance()->createManualProcess(processName);

                            if (!success) {
                                responseStr = "Error: Process '" + processName + "' already exists.";
                            }
                            else {
                                auto processList = ProcessScheduler::getInstance()->getAllProcesses();
                                auto it = std::find_if(processList.begin(), processList.end(),
                                    [&processName](const std::shared_ptr<Process>& procPtr) {
                                        return procPtr && procPtr->getName() == processName;
                                    });

                                if (it != processList.end()) {
                                    std::shared_ptr<Process> targetProcess = *it;
                                    std::string screenName = "screen_" + processName;

                                    ConsoleManager::getInstance()->registerConsole(screenName, [targetProcess]() {
                                        return std::make_shared<ProcessConsole>(targetProcess);
                                        });

                                    this->currentInput = "";

                                    system("cls");
                                    ConsoleManager::getInstance()->switchConsole(screenName);
                                    ConsoleManager::getInstance()->drawConsole();
                                    return;
                                }
                                else {
                                    responseStr = "Error: Process was created but could not be resolved in the tracking list.";
                                }
                            }
                        }
                    }
                    else if (currentInput.length() >= 10 && currentInput.substr(0, 10) == "screen -r ") {
                        std::string processName = currentInput.substr(10);
                        size_t first = processName.find_first_not_of(" \n\r\t");

                        if (first == std::string::npos) {
                            responseStr = "Error: Process name cannot be empty.";
                        }
                        else {
                            size_t last = processName.find_last_not_of(" \n\r\t");
                            processName = processName.substr(first, (last - first + 1));

                            auto processList = ProcessScheduler::getInstance()->getAllProcesses();
                            auto it = std::find_if(processList.begin(), processList.end(),
                                [&processName](const std::shared_ptr<Process>& procPtr) {
                                    return procPtr && procPtr->getName() == processName;
                                });

                            if (it != processList.end()) {
                                std::shared_ptr<Process> targetProcess = *it;
                                std::string screenName = "screen_" + processName;

                                if (targetProcess->getState() == ProcessState::FINISHED) {
                                    responseStr = "Process " + processName + " has already finished.";
                                }
                                else {
                                    ConsoleManager::getInstance()->registerConsole(screenName, [targetProcess]() {
                                        return std::make_shared<ProcessConsole>(targetProcess);
                                        });

                                    this->currentInput = "";

                                    system("cls");
                                    ConsoleManager::getInstance()->switchConsole(screenName);
                                    ConsoleManager::getInstance()->drawConsole();
                                    return;
                                }
                            }
                            else {
                                responseStr = "Error: Process '" + processName + "' not found.";
                            }
                        }
                    }

                    else if (currentInput.length() >= 9 && currentInput.substr(0, 9) == "screen -c") {
                        ParsedScreenCommand parsedCmd;
                        
                        if (CommandParser::parseScreenCommand(currentInput, parsedCmd)) {
                            // Attempt to create the process using your existing scheduler logic
                            bool success = ProcessScheduler::getInstance()->createManualProcess(parsedCmd.processName);
                            
                            if (!success) {
                                responseStr = "Error: Process '" + parsedCmd.processName + "' already exists.";
                            } else {
                                std::stringstream ss;
                                ss << "Command Recognized: screen -c\n";
                                ss << "=> Process '" << parsedCmd.processName << "' created.\n";
                                ss << "=> Memory Size: " << parsedCmd.memorySize << "\n";
                                ss << "=> Instructions Loaded: " << parsedCmd.instructions.size();
                                
                                // NOTE: The process is created, but you still need to pass 
                                // parsedCmd.instructions and parsedCmd.memorySize into your 
                                // targetProcess object here before switching the console screen.
                                
                                responseStr = ss.str();
                            }
                        } else {
                            // Fails regex or violates 1-50 instruction limit
                            responseStr = "invalid command";
                        }
                    }


                    else if (currentInput == "process-smi") {
                        auto scheduler = ProcessScheduler::getInstance();
                        auto memMgr = MemoryManager::getInstance();

                        size_t coresTotal = ConfigManager::getInstance()->getNumCPU();
                        size_t coresUsed = scheduler->getCoresUsed();
                        double cpuUtil = coresTotal > 0 ? (static_cast<double>(coresUsed) / coresTotal) * 100.0 : 0.0;

                        size_t maxMem = memMgr->getTotalMemory();
                        size_t usedMem = memMgr->getUsedMemory();
                        double memUtil = maxMem > 0 ? (static_cast<double>(usedMem) / maxMem) * 100.0 : 0.0;

                        auto allProcesses = scheduler->getAllProcesses();
                        std::stringstream ssProcs;
                        int activeCount = 0;

                        for (const auto& p : allProcesses) {
                            if (p && p->getState() != ProcessState::FINISHED) {
                                size_t physMem = memMgr->getProcessPhysicalMemorySize(p->getPID());
                                size_t virtMem = memMgr->getProcessVirtualMemorySize(p->getPID());
                                if (virtMem == 0) virtMem = ConfigManager::getInstance()->getMemPerProc();

                                ssProcs << std::left << std::setw(20) << p->getName()
                                    << physMem << "B / " << virtMem << "B\n";
                                activeCount++;
                            }
                        }

                        std::stringstream ss;
                        ss << "----------------------------------------------------------------\n";
                        ss << "| PROCESS-SMI V01.00 Driver Version: 01.00                    |\n";
                        ss << "----------------------------------------------------------------\n";
                        ss << "CPU-Util: " << std::fixed << std::setprecision(0) << cpuUtil << "%\n";
                        ss << "Memory Usage: " << usedMem << "B / " << maxMem << "B\n";
                        ss << "Memory Util: " << std::fixed << std::setprecision(0) << memUtil << "%\n";
                        ss << "================================================================\n";
                        ss << "Running processes and memory usage (Physical RAM / Virtual Allocated):\n";
                        ss << "----------------------------------------------------------------\n";
                        if (activeCount == 0) {
                            ss << "No active processes consuming memory.\n";
                        }
                        else {
                            ss << ssProcs.str();
                        }
                        ss << "----------------------------------------------------------------\n";

                        responseStr = ss.str();
                    }
                    else if (currentInput == "vmstat") {
                        auto scheduler = ProcessScheduler::getInstance();
                        auto memMgr = MemoryManager::getInstance();

                        size_t totalMem = memMgr->getTotalMemory();
                        size_t usedMem = memMgr->getUsedMemory();
                        size_t freeMem = memMgr->getFreeMemory();

                        size_t totalCores = ConfigManager::getInstance()->getNumCPU();
                        size_t coresUsed = scheduler->getCoresUsed();
                        size_t idleTicks = totalCores > coresUsed ? totalCores - coresUsed : 0;
                        size_t activeTicks = coresUsed;
                        size_t totalTicks = totalCores;

                        uint64_t pagedIn = memMgr->getPagedInCount();
                        uint64_t pagedOut = memMgr->getPagedOutCount();

                        std::stringstream ss;
                        ss << std::right << std::setw(12) << totalMem << " B total memory\n";
                        ss << std::right << std::setw(12) << usedMem << " B used memory\n";
                        ss << std::right << std::setw(12) << freeMem << " B free memory\n";
                        ss << std::right << std::setw(12) << idleTicks << " idle cpu ticks\n";
                        ss << std::right << std::setw(12) << activeTicks << " active cpu ticks\n";
                        ss << std::right << std::setw(12) << totalTicks << " total cpu ticks\n";
                        ss << std::right << std::setw(12) << pagedIn << " pages paged in\n";
                        ss << std::right << std::setw(12) << pagedOut << " pages paged out\n";

                        responseStr = ss.str();
                    }
                }

                if (!responseStr.empty()) {
                    std::cout << "\n" << responseStr << "\n";
                }
                currentInput = "";
            }
            else {
                std::cout << "\n";
            }
        }
        else if (ch == '\b') {
            if (!currentInput.empty()) currentInput.pop_back();
        }
        else if (ch >= 32 && ch <= 126) {
            currentInput += ch;
        }
    }
}

void MainMenuConsole::drawConsole() const {
    auto now = std::chrono::system_clock::now().time_since_epoch();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    bool showBlinker = (ms / 500) % 2 == 0;
    std::string cursorChar = showBlinker ? "|" : " ";

    std::string prompt = "[" + getCurrentDateTime() + "] > " + currentInput + cursorChar;

    std::cout << "\r" << std::left << std::setw(consoleWidth - 1) << prompt;
}

void MainMenuConsole::setCursorPosition(int x, int y) const {
    COORD coord = { (SHORT)x, (SHORT)y };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
}

void MainMenuConsole::showCursor(bool show) const {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(out, &cursorInfo);
    cursorInfo.bVisible = show;
    SetConsoleCursorInfo(out, &cursorInfo);
}

std::string MainMenuConsole::getCurrentDateTime() const {
    auto now = std::chrono::system_clock::now();
    std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm tm_info;
    localtime_s(&tm_info, &time);
    std::stringstream ss;
    ss << std::put_time(&tm_info, "%m/%d/%Y %I:%M:%S%p");
    return ss.str();
}
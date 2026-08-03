#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#include <string>
#include <vector>
#include <sstream>
#include <regex>

// Struct to safely pass the extracted command details back to the console
struct ParsedScreenCommand {
    std::string processName;
    int memorySize;
    std::vector<std::string> instructions;
};

class CommandParser {
public:
    /**
     * Parses the custom 'screen -c' command.
     */
    static inline bool parseScreenCommand(const std::string& input, ParsedScreenCommand& outCommand) {
        std::regex screenRegex(R"regex(^screen\s+-c\s+(\w+)\s+(\d+)\s+"(.*)"$)regex");
        std::smatch matches;

        // If it doesn't match the strict regex format, it's invalid
        if (!std::regex_match(input, matches, screenRegex)) {
            return false;
        }

        // Extract basic properties
        outCommand.processName = matches[1].str();
        outCommand.memorySize = std::stoi(matches[2].str());
        
        std::string instructionsStr = matches[3].str();
        std::vector<std::string> instructions;
        std::stringstream ss(instructionsStr);
        std::string instruction;

        // Split the instructions string by semicolon
        while (std::getline(ss, instruction, ';')) {
            // Trim leading and trailing whitespace
            instruction.erase(0, instruction.find_first_not_of(" \t\r\n"));
            instruction.erase(instruction.find_last_not_of(" \t\r\n") + 1);
            
            // Ignore empty strings
            if (!instruction.empty()) {
                instructions.push_back(instruction);
            }
        }

        // Validate the instruction count constraint (1 to 50 instructions)
        if (instructions.empty() || instructions.size() > 50) {
            return false;
        }

        // Populate the output struct
        outCommand.instructions = instructions;
        
        return true; 
    }
};

#endif // COMMAND_PARSER_H
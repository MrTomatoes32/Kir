#pragma once

#include <string>

namespace kird {

struct Options {
    bool showConstants = true;
    bool showFunctions = true;
    bool showImports = true;
    bool showClasses = true;
    bool showInstructions = false;
    bool showRepeatedImports = true;
};

void printHelp(const char* programName);

int inspectFile(
    const std::string& filePath,
    const Options& options = {}
);

int checkFile(
    const std::string& filePath
);

} // namespace kird
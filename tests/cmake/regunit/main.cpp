// Writes the units registerUnits registered, one a line, to RESULT_FILE.
#include "Units.h"

#include <fstream>

int main() {
    std::vector<std::string> registry;
    demo::registerUnits(registry);
    std::ofstream out(RESULT_FILE, std::ios::binary);
    for (const std::string& unit : registry)
        out << unit << '\n';
    return out ? 0 : 1;
}

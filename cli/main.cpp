#include "clipclean/Version.hpp"

#include <juce_core/juce_core.h>

#include <cstdio>
#include <string_view>

namespace {

constexpr int exitOk = 0;
constexpr int exitUsage = 1;

void printUsage()
{
    std::puts("usage: clipclean-cli --version");
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--version") {
        const auto juceVersion = juce::SystemStats::getJUCEVersion();
        std::printf("clipclean-cli %.*s (%s)\n", static_cast<int>(clipclean::version().size()),
                    clipclean::version().data(), juceVersion.toRawUTF8());
        return exitOk;
    }

    printUsage();
    return exitUsage;
}

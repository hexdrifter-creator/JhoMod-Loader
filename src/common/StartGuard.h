#pragma once

// JhoMod: safe mode. If the game closes twice in a row while it starts, the loader stays off the next time,
// so it can never keep the game from opening. Header-only, so tests/loader_test.cpp can check it alone.

#include <filesystem>
#include <fstream>

struct StartGuard
{
    static constexpr int cMaxFailedStarts = 2;

    // Call before starting. False means: stay off this time.
    static bool Begin(const std::filesystem::path& acFile)
    {
        int failedStarts = 0;
        {
            std::ifstream input(acFile);
            if (!(input >> failedStarts) || failedStarts < 0)
                failedStarts = 0;
        }

        if (failedStarts >= cMaxFailedStarts)
        {
            Finish(acFile); // the next start is a normal one
            return false;
        }

        std::ofstream(acFile) << failedStarts + 1;
        return true;
    }

    // Call when the game is running well, or when it closes normally.
    static void Finish(const std::filesystem::path& acFile)
    {
        std::error_code ec;
        std::filesystem::remove(acFile, ec);
    }
};

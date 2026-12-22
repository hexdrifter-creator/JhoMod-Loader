// JhoMod Loader checks. GitHub Actions runs them on Windows after every build.
//   loader_test unit                      checks the settings and path helpers
//   loader_test load <file.asi> <notice>  loads the real plugin; <notice> says if a message to the player is expected (1 or 0)

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>

#include "../src/common/SafeFile.h"

#ifdef _WIN32
#include <Windows.h>
#endif

static int s_failed = 0;

static void Check(const bool acOk, const char* acpName)
{
    std::printf("%s  %s\n", acOk ? "ok  " : "FAIL", acpName);
    if (!acOk)
        ++s_failed;
}

static int Unit()
{
    namespace fs = std::filesystem;
    using nlohmann::json;

    const auto config = json::parse(R"({"yes":true,"text":"x","negative":-1,"size":20,"null":null})");
    Check(SafeValue(config, "yes", false), "reads a value");
    Check(SafeValue(config, "missing", true), "missing value: default");
    Check(!SafeValue(config, "text", false), "wrong type: default");
    Check(SafeValue(config, "null", 7) == 7, "null: default");
    Check(SafeValue<uint64_t>(config, "negative", 1000) == 1000, "negative count: default");
    Check(SafeValue<uint64_t>(config, "size", 1000) == 20, "reads a count");
    Check(SafeValue(json::array({1, 2}), "yes", true), "damaged file: default");

    const auto folder = fs::temp_directory_path() / "jhomod_loader_test";
    fs::create_directories(folder);
    const auto file = folder / "config.json";
    Check(SafeSaveJson(file, config) && SafeSaveJson(file, {{"b", 2}}), "saves and replaces");
    {
        std::ifstream input(file);
        Check(json::parse(input, nullptr, false) == json({{"b", 2}}), "saved file is complete");
    }
    Check(!fs::exists(folder / "config.json.tmp"), "no temporary file left");
    Check(SafeSaveJson(file, {{"name", std::string("bad \xff text")}}), "invalid text does not stop the save");
    Check(!SafeSaveJson(folder / "missing" / "config.json", config), "missing folder: reports the failure");
    fs::remove_all(folder);

    Check(IsInsideModFolder("data/file.txt"), "file in the mod folder: allowed");
    Check(IsInsideModFolder("."), "the mod folder: allowed");
    Check(IsInsideModFolder("..name/file..txt"), "dots in a name: allowed");
    Check(!IsInsideModFolder(""), "empty path: refused");
    Check(!IsInsideModFolder(".."), "folder above: refused");
    Check(!IsInsideModFolder("../other"), "other mod: refused");
    Check(!IsInsideModFolder("a/../../b"), "hidden way up: refused");
    Check(!IsInsideModFolder("/x"), "root path: refused");
#ifdef _WIN32
    Check(!IsInsideModFolder("C:\\x") && !IsInsideModFolder("C:x") && !IsInsideModFolder("a\\..\\..\\b"), "Windows paths: refused");
#endif
    return s_failed;
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::strcmp(argv[1], "unit") == 0)
        return Unit();

#ifdef _WIN32
    if (argc == 4 && std::strcmp(argv[1], "load") == 0)
    {
        Check(LoadLibraryA(argv[2]) != nullptr, "the plugin loads");
        Sleep(3000);
        const bool notice = FindWindowW(nullptr, L"JhoMod Loader") != nullptr;
        Check(notice == (argv[3][0] == '1'), notice ? "message to the player: shown" : "message to the player: none");
        return s_failed;
    }
#endif
    return 2;
}

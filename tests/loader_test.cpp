// JhoMod Loader checks. GitHub Actions runs them on Windows after every build.
//   loader_test unit                      checks the settings and path helpers
//   loader_test load <file.asi> <notice>  loads the real plugin; <notice> says if a message to the player is expected (1 or 0)

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>

#include "../src/common/SafeFile.h"
#include "../src/common/StartGuard.h"

#ifdef _WIN32
#include <Windows.h>
#include <DbgHelp.h>

// If the program gets stuck, say where instead of waiting forever.
static DWORD WINAPI Watchdog(LPVOID apMainThread)
{
    Sleep(20000);
    std::printf("FAIL  stuck for 20 seconds\n");

    EnumWindows(
        [](HWND aWindow, LPARAM) -> BOOL
        {
            DWORD process = 0;
            GetWindowThreadProcessId(aWindow, &process);
            if (process == GetCurrentProcessId())
            {
                wchar_t title[256] = {};
                InternalGetWindowText(aWindow, title, 256);
                std::printf("  window: %ls\n", title);
            }
            return TRUE;
        },
        0);

    const auto thread = static_cast<HANDLE>(apMainThread);
    const auto process = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(process, nullptr, TRUE);
    SuspendThread(thread);

    CONTEXT context = {};
    context.ContextFlags = CONTEXT_FULL;
    GetThreadContext(thread, &context);

    STACKFRAME64 frame = {};
    frame.AddrPC = {context.Rip, 0, AddrModeFlat};
    frame.AddrFrame = {context.Rbp, 0, AddrModeFlat};
    frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
    for (int i = 0; i < 40; ++i)
    {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) || frame.AddrPC.Offset == 0)
            break;

        alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256] = {};
        auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        IMAGEHLP_MODULE64 module = {};
        module.SizeOfStruct = sizeof(module);
        SymGetModuleInfo64(process, frame.AddrPC.Offset, &module);
        SymFromAddr(process, frame.AddrPC.Offset, nullptr, symbol);
        std::printf("  %s + %llx  %s\n", module.ModuleName, frame.AddrPC.Offset - module.BaseOfImage, symbol->Name);
    }

    TerminateProcess(process, 3);
    return 0;
}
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

    const auto start = folder / "starting.txt";
    Check(StartGuard::Begin(start) && StartGuard::Begin(start), "safe mode: the first two starts are normal");
    Check(!StartGuard::Begin(start), "safe mode: off after two failed starts");
    Check(StartGuard::Begin(start), "safe mode: normal again afterwards");
    StartGuard::Finish(start);
    Check(!fs::exists(start), "safe mode: a good start clears the count");
    std::ofstream(start) << "damaged";
    Check(StartGuard::Begin(start), "safe mode: a damaged count is ignored");
    Check(StartGuard::Begin(folder / "missing" / "starting.txt"), "safe mode: no permission to write, normal start");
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
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    if (argc == 2 && std::strcmp(argv[1], "unit") == 0)
        return Unit();

#ifdef _WIN32
    if (argc == 4 && std::strcmp(argv[1], "load") == 0)
    {
        HANDLE self = nullptr;
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &self, 0, FALSE, DUPLICATE_SAME_ACCESS);
        CreateThread(nullptr, 0, Watchdog, self, 0, nullptr);
        Sleep(500);

        std::printf("loading\n");
        Check(LoadLibraryA(argv[2]) != nullptr, "the plugin loads");
        Sleep(3000);
        const bool notice = FindWindowW(nullptr, L"JhoMod Loader") != nullptr;
        Check(notice == (argv[3][0] == '1'), notice ? "message to the player: shown" : "message to the player: none");
        std::printf("closing\n");
        return s_failed;
    }
#endif
    return 2;
}

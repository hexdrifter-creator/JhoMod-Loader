#include <stdafx.h>

#include "CET.h"

#include "Options.h"
#include "common/ScopeGuard.h"
#include "common/StartGuard.h"

void OptionsInitHook();
void DisableVignettePatch();
void DisableBoundaryTeleportPatch();

static HANDLE s_modInstanceMutex = nullptr;

using namespace std::chrono_literals;

// JhoMod: the original Cyber Engine Tweaks always wins. Two loaders at once would crash the game.
static bool IsOriginalCETInstalled()
{
    wchar_t exePath[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    const auto root = std::filesystem::path(exePath).parent_path();

    std::error_code ec;
    return GetModuleHandleW(L"cyber_engine_tweaks.asi") != nullptr || std::filesystem::exists(root / L"plugins" / L"cyber_engine_tweaks.asi", ec) ||
           std::filesystem::exists(root / L"cyber_engine_tweaks.asi", ec);
}

// JhoMod: tell the player why the menu is missing instead of failing silently. Own thread, so the game keeps loading.
static DWORD WINAPI ShowWrongVersionNotice(LPVOID)
{
    MessageBoxW(
        nullptr,
        L"JhoMod Loader is not ready for this version of the game yet.\nThe game will open normally, but the mods that need the loader will not work.\nPlease look for an update on the mod page.\n\n"
        L"JhoMod Loader todav\u00EDa no es compatible con esta versi\u00F3n del juego.\nEl juego abrir\u00E1 normal, pero sin los mods que usan el cargador.\nBusca una actualizaci\u00F3n en la p\u00E1gina del mod.",
        L"JhoMod Loader", MB_ICONINFORMATION | MB_OK | MB_SETFOREGROUND);
    return 0;
}

static std::filesystem::path GetExePath()
{
    wchar_t exePath[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    return exePath;
}

static bool IsGame()
{
    return _wcsicmp(GetExePath().filename().c_str(), L"Cyberpunk2077.exe") == 0;
}

static std::filesystem::path GetLoaderFolder()
{
    return GetExePath().parent_path() / L"plugins" / L"jhomod_loader";
}

static std::filesystem::path GetStartFile()
{
    return GetLoaderFolder() / L"starting.txt";
}

// Only the game counts, not other programs in its folder
static void FinishStart()
{
    if (IsGame())
        StartGuard::Finish(GetStartFile());
}

static DWORD WINAPI ShowSafeModeNotice(LPVOID)
{
    MessageBoxW(
        nullptr,
        L"The game closed twice while starting, so JhoMod Loader is off this time and the game can open.\nNext time it will start normally. If this happens again, remove the last mod you installed.\n\n"
        L"El juego se cerr\u00F3 dos veces al iniciar, as\u00ED que JhoMod Loader est\u00E1 apagado esta vez para que pueda abrir.\nLa pr\u00F3xima vez iniciar\u00E1 normal. Si vuelve a pasar, quita el \u00FAltimo mod que instalaste.",
        L"JhoMod Loader", MB_ICONWARNING | MB_OK | MB_SETFOREGROUND);
    return 0;
}

// JhoMod: with the original installed, mods in this loader's folder would stay silent. Say why, but only in the game and only if there are any.
static bool HasOwnMods()
{
    if (!IsGame())
        return false;

    std::error_code ec;
    for (auto it = std::filesystem::directory_iterator(GetLoaderFolder() / L"mods", ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
    {
        std::error_code modError;
        if (std::filesystem::exists(it->path() / L"init.lua", modError))
            return true;
    }
    return false;
}

static DWORD WINAPI ShowOtherLoaderNotice(LPVOID)
{
    MessageBoxW(
        nullptr,
        L"JhoMod Loader is off because Cyber Engine Tweaks is installed. Both cannot run at the same time.\nTo use your JhoMod mods, move the file cyber_engine_tweaks.asi out of bin\\x64\\plugins.\n\n"
        L"JhoMod Loader est\u00E1 apagado porque tienes Cyber Engine Tweaks. No pueden funcionar los dos a la vez.\nPara usar tus mods de JhoMod, saca el archivo cyber_engine_tweaks.asi de bin\\x64\\plugins.",
        L"JhoMod Loader", MB_ICONINFORMATION | MB_OK | MB_SETFOREGROUND);
    return 0;
}

// JhoMod: any other start-up problem. The log has the details.
static DWORD WINAPI ShowStartFailedNotice(LPVOID)
{
    MessageBoxW(
        nullptr,
        L"JhoMod Loader could not start, so the mods that need it will not work. The game will open normally.\nInstall it again. If this keeps happening, send the file jhomod_loader.log to the mod author.\n\n"
        L"JhoMod Loader no pudo iniciar, as\u00ED que los mods que lo usan no funcionar\u00E1n. El juego abrir\u00E1 normal.\nInst\u00E1lalo de nuevo. Si sigue pasando, env\u00EDa el archivo jhomod_loader.log al autor del mod.",
        L"JhoMod Loader", MB_ICONWARNING | MB_OK | MB_SETFOREGROUND);
    return 0;
}

static void ShowNotice(const LPTHREAD_START_ROUTINE apNotice)
{
    if (const auto thread = CreateThread(nullptr, 0, apNotice, nullptr, 0, nullptr))
        CloseHandle(thread);
}

static void Initialize()
{
    if (IsOriginalCETInstalled())
    {
        if (HasOwnMods())
            ShowNotice(ShowOtherLoaderNotice);
        return;
    }

    if (IsGame() && !StartGuard::Begin(GetStartFile()))
    {
        ShowNotice(ShowSafeModeNotice);
        return;
    }

    JhoModStartup::IsStarting = true;
    const ScopeGuard cStartupFinished([] { JhoModStartup::IsStarting = false; });

    try
    {
        MH_Initialize();

        CET::Initialize();

        const auto& options = CET::Get().GetOptions();

        // single instance check
        s_modInstanceMutex = CreateMutex(nullptr, TRUE, TEXT("JhoMod Loader Module Instance"));
        if (s_modInstanceMutex == nullptr)
            return;

        // initialize patches

        if (options.Patches.DisableVignette)
            DisableVignettePatch();

        if (options.Patches.DisableBoundaryTeleport)
            DisableBoundaryTeleportPatch();

        OptionsInitHook();

        MH_EnableHook(nullptr);
    }
    catch (const std::exception& e)
    {
        FinishStart(); // a handled problem is not a crash

        // Remove the hooks so queued tasks cannot run on the destroyed instance.
        if (const auto logger = spdlog::get("main"))
            logger->error("JhoMod Loader failed to start: {}", e.what());

        const std::string reason = e.what();
        if (reason == "Unsupported version" || reason == "Unknown version")
            ShowNotice(ShowWrongVersionNotice);
        else if (reason != "Not Cyberpunk2077.exe") // other programs in the game folder also load the plugins
            ShowNotice(ShowStartFailedNotice);

        MH_Uninitialize();
    }
    catch (...)
    {
        FinishStart();
        ShowNotice(ShowStartFailedNotice);
        MH_Uninitialize();
    }
}

static void Shutdown()
{
    bool inGameProcess = false;

    if (s_modInstanceMutex)
    {
        inGameProcess = CET::Get().GetOptions().ExeValid;
        FinishStart(); // closed normally

        MH_DisableHook(nullptr);
        MH_Uninitialize();

        CET::Shutdown();

        ReleaseMutex(s_modInstanceMutex);
    }

    if (inGameProcess)
    {
        // flush main log (== default logger)
        spdlog::default_logger()->flush();
        spdlog::get("scripting")->flush();
    }
}

BOOL APIENTRY DllMain(HMODULE mod, DWORD ul_reason_for_call, LPVOID)
{
    // Not safe to do this, the DLL uses thread_local storage
    //DisableThreadLibraryCalls(mod);

    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH: Initialize(); break;
    case DLL_PROCESS_DETACH: Shutdown(); break;
    default: break;
    }

    return TRUE;
}

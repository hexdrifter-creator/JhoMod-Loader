#include <stdafx.h>

#include "config/CETVersion.h"
#include "Paths.h"
#include "Utils.h"
#include "common/SafeFile.h"
#include "RED4ext/Api/v1/Runtime.hpp"

void PatchesSettings::Load(const nlohmann::json& aConfig)
{
    AsyncCompute = SafeValue(aConfig, "disable_async_compute", AsyncCompute);
    Antialiasing = SafeValue(aConfig, "disable_antialiasing", Antialiasing);
    DisableVignette = SafeValue(aConfig, "disable_vignette", DisableVignette);
    DisableBoundaryTeleport = SafeValue(aConfig, "disable_boundary_teleport", DisableBoundaryTeleport);
    DisableWin7Vsync = SafeValue(aConfig, "disable_win7_vsync", DisableWin7Vsync);
}

nlohmann::json PatchesSettings::Save() const
{
    return {
        {"disable_async_compute", AsyncCompute},  {"disable_antialiasing", Antialiasing},
        {"disable_vignette", DisableVignette},    {"disable_boundary_teleport", DisableBoundaryTeleport},
        {"disable_win7_vsync", DisableWin7Vsync},
    };
}

void PatchesSettings::ResetToDefaults()
{
    *this = {};
}

void FontSettings::Load(const nlohmann::json& aConfig)
{
    Path = SafeValue(aConfig, "path", Path);
    Language = SafeValue(aConfig, "language", Language);
    BaseSize = SafeValue(aConfig, "base_size", BaseSize);
    OversampleHorizontal = SafeValue(aConfig, "oversample_horizontal", OversampleHorizontal);
    OversampleVertical = SafeValue(aConfig, "oversample_vertical", OversampleVertical);

    // JhoMod: values out of range would break the font and close the game
    BaseSize = std::clamp(BaseSize, 8.0f, 96.0f);
    OversampleHorizontal = std::clamp(OversampleHorizontal, 1, 8);
    OversampleVertical = std::clamp(OversampleVertical, 1, 8);
}

nlohmann::json FontSettings::Save() const
{
    return {{"path", Path}, {"language", Language}, {"base_size", BaseSize}, {"oversample_horizontal", OversampleHorizontal}, {"oversample_vertical", OversampleVertical}};
}

void FontSettings::ResetToDefaults()
{
    *this = {};
}

void DeveloperSettings::Load(const nlohmann::json& aConfig)
{
    RemoveDeadBindings = SafeValue(aConfig, "remove_dead_bindings", RemoveDeadBindings);
    EnableImGuiAssertions = SafeValue(aConfig, "enable_imgui_assertions", EnableImGuiAssertions);
    DumpGameOptions = SafeValue(aConfig, "dump_game_options", DumpGameOptions);
    MaxLinesConsoleHistory = SafeValue(aConfig, "max_lines_console_history", MaxLinesConsoleHistory);
    PersistentConsole = SafeValue(aConfig, "persistent_console", PersistentConsole);
    EnableJIT = SafeValue(aConfig, "enable_jit", EnableJIT);
    ShowTools = SafeValue(aConfig, "show_tools", ShowTools);

    // set global "Enable ImGui Assertions"
    g_ImGuiAssertionsEnabled = EnableImGuiAssertions;
}

nlohmann::json DeveloperSettings::Save() const
{
    // set global "Enable ImGui Assertions"
    g_ImGuiAssertionsEnabled = EnableImGuiAssertions;

    return {{"remove_dead_bindings", RemoveDeadBindings},          {"enable_imgui_assertions", EnableImGuiAssertions}, {"dump_game_options", DumpGameOptions},
            {"max_lines_console_history", MaxLinesConsoleHistory}, {"persistent_console", PersistentConsole},          {"enable_jit", EnableJIT},
            {"show_tools", ShowTools}};
}

void DeveloperSettings::ResetToDefaults()
{
    *this = {};

    // set global "Enable ImGui Assertions"
    g_ImGuiAssertionsEnabled = EnableImGuiAssertions;
}

void Options::Load()
{
    const auto path = GetAbsolutePath(m_paths.Config(), "", false);
    if (path.empty())
        return;

    std::ifstream configFile(path);
    if (!configFile)
        return;

    auto config = nlohmann::json::parse(configFile, nullptr, false);

    if (config.is_discarded() || !config.is_object())
    {
        Log::Warn("Failed to parse config.json, using default config instead.");
        return;
    }

    // patches config
    const auto& patchesConfig = config["patches"];
    if (!patchesConfig.empty())
        Patches.Load(patchesConfig);

    // font config
    const auto& fontConfig = config["font"];
    if (!fontConfig.empty())
        Font.Load(fontConfig);

    // developer config
    const auto& developerConfig = config["developer"];
    if (!developerConfig.empty())
        Developer.Load(developerConfig);
}

void Options::Save() const
{
    nlohmann::json config = {{"patches", Patches.Save()}, {"font", Font.Save()}, {"developer", Developer.Save()}};

    const auto path = GetAbsolutePath(m_paths.Config(), "", true);
    if (!SafeSaveJson(path, config))
        Log::Warn("Failed to save config.json.");
}

void Options::ResetToDefaults()
{
    Patches.ResetToDefaults();
    Font.ResetToDefaults();
    Developer.ResetToDefaults();

    Save();
}

Options::Options(Paths& aPaths)
    : m_paths(aPaths)
{
    const auto* exePathStr = aPaths.Executable().native().c_str();
    const auto verInfoSz = GetFileVersionInfoSize(exePathStr, nullptr);
    if (verInfoSz)
    {
        const auto verInfo = std::make_unique<BYTE[]>(verInfoSz);
        if (GetFileVersionInfo(exePathStr, 0, verInfoSz, verInfo.get()))
        {
            struct
            {
                WORD Language;
                WORD CodePage;
            }* pTranslations;

            UINT transBytes = 0;
            if (VerQueryValue(verInfo.get(), TEXT("\\VarFileInfo\\Translation"), reinterpret_cast<void**>(&pTranslations), &transBytes))
            {
                UINT dummy;
                TCHAR* productName = nullptr;
                TCHAR subBlock[64];
                for (UINT i = 0; i < (transBytes / sizeof(*pTranslations)); i++)
                {
                    _stprintf(subBlock, TEXT("\\StringFileInfo\\%04x%04x\\ProductName"), pTranslations[i].Language, pTranslations[i].CodePage);
                    if (VerQueryValue(verInfo.get(), subBlock, reinterpret_cast<void**>(&productName), &dummy))
                        if (_tcscmp(productName, TEXT("Cyberpunk 2077")) == 0)
                        {
                            ExeValid = true;
                            break;
                        }
                }
            }
        }
    }
    // check if exe name matches in case previous check fails
    ExeValid = ExeValid || aPaths.Executable().filename() == "Cyberpunk2077.exe";

    if (!ExeValid)
        throw std::runtime_error("Not Cyberpunk2077.exe");

    set_default_logger(CreateLogger(GetAbsolutePath(L"jhomod_loader.log", m_paths.CETRoot(), true), "main", nullptr, "[%Y-%m-%d %H:%M:%S UTC%z] [%l] [%!] [%t] %v"));

    Log::Info("JhoMod Loader is starting (based on Cyber Engine Tweaks)...");

    GameImage.Initialize();

    if (GameImage.FileVersion.major != 0)
    {
        Log::Info("CET version {}", CET_VERSION_FULL);
        Log::Info("Game version {}.{}.{}.{}", GameImage.FileVersion.major, GameImage.FileVersion.minor, GameImage.FileVersion.build, GameImage.FileVersion.revision);
        Log::Info("Root path: \"{}\"", UTF16ToUTF8(aPaths.GameRoot().native()));
        Log::Info("JhoMod Loader path: \"{}\"", UTF16ToUTF8(aPaths.CETRoot().native()));
        Log::Info("Lua scripts search path: \"{}\"", UTF16ToUTF8(aPaths.ModsRoot().native()));

        if (!Image::IsVettedBuild(GameImage.FileVersion))
        {
            const auto [smajor, sminor] = Image::GetSupportedVersion();
            Log::Error("Unsupported game version! Only {}.{:02d} is supported.", smajor, sminor);
            throw std::runtime_error("Unsupported version");
        }
    }
    else
    {
        Log::Info("Unknown Game Version, update the mod");
        throw std::runtime_error("Unknown version");
    }

    Load();
    Save();
}

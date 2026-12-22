#pragma once

// JhoMod: settings files must never be able to stop the loader. Header-only, so tests/loader_test.cpp can check it alone.

#include <filesystem>
#include <fstream>
#include <string>
#include <type_traits>

#include <nlohmann/json.hpp>

// Reads a value, or returns the default if it is missing or has the wrong type.
template <class T> T SafeValue(const nlohmann::json& acJson, const char* acpKey, const T& acDefault)
{
    if (!acJson.is_object())
        return acDefault;

    const auto it = acJson.find(acpKey);
    if (it == acJson.end())
        return acDefault;

    if constexpr (std::is_unsigned_v<T> && !std::is_same_v<T, bool>)
    {
        if (!it->is_number_unsigned())
            return acDefault;
    }

    try
    {
        return it->template get<T>();
    }
    catch (const nlohmann::json::exception&)
    {
        return acDefault;
    }
}

// Writes a temporary file first and then swaps it in, so a crash or a power cut cannot leave a half-written file.
inline bool SafeSaveJson(const std::filesystem::path& acPath, const nlohmann::json& acJson)
{
    if (acPath.empty())
        return false;

    // invalid UTF-8 (a mod name, for example) is replaced instead of throwing
    const std::string cText = acJson.dump(4, ' ', false, nlohmann::json::error_handler_t::replace);

    auto temporary = acPath;
    temporary += L".tmp";

    bool written = false;
    {
        std::ofstream file(temporary);
        file << cText << std::endl;
        written = file.good();
    }

    std::error_code ec;
    if (written)
    {
        std::filesystem::rename(temporary, acPath, ec);
        if (!ec)
            return true;
    }
    std::filesystem::remove(temporary, ec);

    return false;
}

// True if a path, relative to a mod folder, stays inside it.
inline bool IsInsideModFolder(const std::filesystem::path& acRelativePath)
{
    if (acRelativePath.empty() || acRelativePath.has_root_path())
        return false;

    for (const auto& part : acRelativePath)
    {
        if (part == L"..")
            return false;
    }
    return true;
}

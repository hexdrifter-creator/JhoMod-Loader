set_xmakever("3.1")

set_languages("cxx20")
set_arch("x64")

add_rules("mode.debug","mode.releasedbg", "mode.release")
add_rules("c.unity_build")

add_cxflags("/bigobj", "/MP", "/EHsc")
add_defines("UNICODE", "_UNICODE", "_CRT_SECURE_NO_WARNINGS")

if is_mode("debug") then
    set_optimize("none")
    set_warnings("all")
    set_policy("build.optimization.lto", false)
elseif is_mode("releasedbg") then
    set_optimize("fastest")
    set_warnings("all")
    set_policy("build.optimization.lto", true)
elseif is_mode("release") then
    set_strip("all")
    set_optimize("fastest")
    set_warnings("all", "error")
    set_policy("build.optimization.lto", true)
end

set_symbols("debug")
set_runtimes(is_mode("release") and "MD" or "MDd");

add_requireconfs("**", { configs = {
    --debug = is_mode("debug"), -- This seems to cause compilation issues recently and probably has little benefit anyway
    lto = not is_mode("debug"),
    shared = false,
    vs_runtime = is_mode("release") and "MD" or "MDd" } })

-- JhoMod: fixed versions, so every build uses the libraries that were reviewed
add_requires("spdlog 1.11.0")
add_requires("nlohmann_json 3.12.0")
add_requires("hopscotch-map 2.4.0")
add_requires("minhook 1.3.4")
add_requires("mem 1.0.0")
add_requires("tiltedcore 0.2.9")
add_requires("sqlite3 3.55.0+0")
add_requires("xbyak v7.06")
add_requires("stb 2026.03.18")
add_requires("sol2 3.5.0", { configs = { includes_lua = false } })
add_requires("openrestry-luajit v2.1-20230119", { configs = { gc64 = true } })
add_requireconfs("tiltedcore.mimalloc", {version = "2.2.4", override = true, configs = {rltgenrandom = true}})
add_requires("fribidi 1.0.18")

local imguiUserConfig = string.gsub(path.absolute("src/imgui_impl/imgui_user_config.h"), "\\", "/")
add_requires("imgui v1.91.1-docking", { configs = { wchar32 = true, freetype = true, user_config = imguiUserConfig } })

target("RED4ext.SDK")
    set_kind("headeronly")
    set_group("vendor")
    add_headerfiles("vendor/RED4ext.SDK/include/**.hpp")
    add_includedirs("vendor/RED4ext.SDK/include/", { public = true })
    on_install(function() end)

target("jhomod_loader")
    add_defines("WIN32_LEAN_AND_MEAN", "NOMINMAX", "WINVER=0x0601", "SOL_ALL_SAFETIES_ON", "SOL_LUAJIT=1", "SOL_EXCEPTIONS_SAFE_PROPAGATION", "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_WCHAR_FILENAMES", "SPDLOG_WCHAR_SUPPORT", "IMGUI_USER_CONFIG=\""..imguiUserConfig.."\"") -- WINVER=0x0601 == Windows 7xmake
    set_pcxxheader("src/stdafx.h")
    set_kind("shared")
    set_license("GPL-3.0")
    -- False positive: xmake flags static LGPL packages (fribidi) on GPL-3.0 targets even though LGPL is GPL-compatible
    set_policy("check.target_package_licenses", false)

    set_configdir(path.join("src", "config"))
    add_configfiles("src/xmake/**.in")

    add_files("src/**.cpp", "src/**.rc")
    add_headerfiles("src/**.h")
    add_includedirs("src/", "build/")
    add_syslinks("User32", "Version", "d3d11", "dxgi")
    add_packages("spdlog", "nlohmann_json", "minhook", "hopscotch-map", "imgui", "mem", "sol2", "tiltedcore", "sqlite3", "openrestry-luajit", "xbyak", "stb", "fribidi")
    add_deps("RED4ext.SDK")

    -- Set up basic config variables.
    -- Required for us to set up something here first to be able to access and modify "configvars"
    -- in `on_load`, there seems to be no way to do this otherwise at the moment.
    set_configvar("CET_PRODUCT_NAME", "JhoMod Loader")

    on_load(function(target)
        -- Set filename based on project name
        target:set("basename", target:name())
        target:set("extension", ".asi")

        -- Get a list of existing target config variables.
        local configVars = target:get("configvar")

        -- Set up other basic config variables.
        configVars.CET_CURRENT_YEAR = tonumber(os.date("%Y"))
        configVars.CET_GROUP_NAME = "JhoMod"
        configVars.CET_FILE_NAME = target:filename();

        -- Set up build type.
        if is_mode("release") then
          configVars.CET_DEBUG_BUILD = 0
        else
          configVars.CET_DEBUG_BUILD = 1
          target:add("defines", "CET_DEBUG")
        end

        -- Emulate GIT_<XXX> XMake Git builtins so we can parse them ourselves.
        -- Unable to use and access builtins unfortunately. This is taken directly from XMake source.
        configVars.CET_GIT_TAG = os.iorun("git describe --tags"):gsub("%s", "")
        configVars.CET_GIT_TAG_LONG = os.iorun("git describe --tags --long"):gsub("%s", "")
        configVars.CET_GIT_BRANCH = os.iorun("git rev-parse --abbrev-ref HEAD"):gsub("%s", "")
        configVars.CET_GIT_COMMIT = os.iorun("git rev-parse --short HEAD"):gsub("%s", "")
        configVars.CET_GIT_COMMIT_LONG = os.iorun("git rev-parse HEAD"):gsub("%s", "")
        configVars.CET_GIT_COMMIT_DATE = os.iorun("git log -1 --date=format:%Y%m%d%H%M%S --format=%ad"):gsub("%s", "")

        -- Split tag so we can easily extract version from it.
        local splitGitTag = configVars.CET_GIT_TAG:split("%.")
        assert(#splitGitTag == 3)

        -- Setup version variables.
        configVars.CET_VERSION_MAJOR = tonumber(splitGitTag[1]:match("%d+"))
        configVars.CET_VERSION_MINOR = tonumber(splitGitTag[2]:match("%d+"))
        configVars.CET_VERSION_PATCH = tonumber(splitGitTag[3]:match("%d+"))
        configVars.CET_VERSION_SIMPLE = format(
            "%d.%d.%d",
            configVars.CET_VERSION_MAJOR,
            configVars.CET_VERSION_MINOR,
            configVars.CET_VERSION_PATCH)
        configVars.CET_VERSION_FULL = format(
            "%s [%s]",
            configVars.CET_GIT_TAG,
            configVars.CET_GIT_BRANCH)
        configVars.CET_VERSION = configVars.CET_VERSION_FULL

        -- Push new list to target.
        target:add("configvar", configVars)
    end)

    on_package(function(target)
        import("net.http")

        local bin = "package/bin/x64"
        local root = bin .. "/plugins/jhomod_loader"
        os.tryrm("package")

        -- JhoMod: a fixed revision, and the build stops if a file is not the expected one
        local revision = "0ec593aa569ed90e91ea54e7abf353135740233b"
        local resources = {
            ["usedhashes.kark"] = "e1f2bf54f5d24660a4a8ecff5694b39d2ca9db4a4a8ca3c3a8900dc71477a9e2",
            ["tweakdbstr.kark"] = "ea74ca46375c414514d5b8577702c51c1ba55db06d24aaf73901541d212f5ebb"
        }
        os.mkdir(root .. "/tweakdb")
        for name, expected in pairs(resources) do
            local file = root .. "/tweakdb/" .. name
            http.download("https://github.com/WolvenKit/WolvenKit/raw/" .. revision .. "/WolvenKit.Common/Resources/" .. name, file)
            assert(hash.sha256(file) == expected, "%s is not the expected file", name)
        end
        assert(hash.sha256("vendor/asiloader/version.dll") == "67565dd7f899c0e4ee3903b1cc8078ff20ca80b8100497c6ac813392e431d443", "version.dll is not the expected file")

        os.mkdir(root .. "/scripts")
        os.cp("scripts/*", root .. "/scripts")

        os.mkdir(root .. "/fonts")
        os.cp("fonts/*", root .. "/fonts")

        os.cp("vendor/asiloader/*", bin .. "/")

        os.mkdir(root .. "/licenses")
        os.cp("NOTICE.md", root .. "/licenses/NOTICE.txt")
        os.cp("LICENSE", root .. "/licenses/LICENSE.txt")
        os.cp("LICENSE-EXCEPTION", root .. "/licenses/LICENSE-EXCEPTION.txt")
        os.cp("LICENSE-MIT", root .. "/licenses/LICENSE-MIT.txt")
        os.cp("ThirdParty_LICENSES", root .. "/licenses/ThirdParty_LICENSES.txt")

        -- the exact source of this build, as the GPL asks
        local readme = io.readfile("README_PLAYERS.txt")
        readme = readme:gsub("@VERSION@", (os.iorun("git describe --tags"):gsub("%s", "")))
        readme = readme:gsub("@COMMIT@", (os.iorun("git rev-parse HEAD"):gsub("%s", "")))
        io.writefile(root .. "/README.txt", readme)

        os.cp(target:targetfile(), bin .. "/plugins/")
    end)

    on_install(function(target)
        cprint("${green bright}Installing JhoMod Loader ..")
        assert(os.isdir("$(installpath)"), format("The path in your configuration doesn't exist or isn't a directory.\n\tUse the follow command to set install path:\n\txmake f --installpath=%s", [["C:\Program Files (x86)\Steam\steamapps\common\Cyberpunk 2077\bin\x64\plugins"]]))
        os.cp(target:targetfile(), "$(installpath)")
        cprint("JhoMod Loader installed at: ${underline}%s", "$(installpath)")
    end)

-- JhoMod: checks that GitHub Actions runs after every build. fake_game says it is an unknown version of the game.
for _, name in ipairs({"loader_test", "fake_game"}) do
    target(name)
        set_default(false)
        set_kind("binary")
        add_files("tests/loader_test.cpp")
        if name == "fake_game" then
            add_files("tests/fake_game.rc")
        end
        add_packages("nlohmann_json")
        add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN")
        add_syslinks("User32", "DbgHelp")
    target_end()
end

option("installpath")
    set_default("installpath")
    set_showmenu(true)
    set_description("Set the path to install jhomod_loader.asi to.", "e.g.", format("\t-xmake f --installpath=%s", [["C:\Program Files (x86)\Steam\steamapps\common\Cyberpunk 2077\bin\x64\plugins"]]))

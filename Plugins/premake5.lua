-- ========== Dynamic Marketplace Plugins Generator ==========

newoption {
    trigger = "project",
    value = "PATH",
    description = "Optional path to a TimeEngine project directory containing Source/ and/or Plugins/"
}

local rootDir = _MAIN_SCRIPT_DIR or _WORKING_DIR or "."
local allPlugins = {}

for _, p in ipairs(os.matchfiles(rootDir .. "/Plugins/Shipping/*/*.teplugin")) do table.insert(allPlugins, p) end
for _, p in ipairs(os.matchfiles(rootDir .. "/Plugins/Experimental/*/*.teplugin")) do table.insert(allPlugins, p) end

-- Optional per-project plugin discovery (--project=<path>)
local userProjectDir = _OPTIONS["project"]
if userProjectDir and userProjectDir ~= "" then
    userProjectDir = path.getabsolute(userProjectDir)
    for _, p in ipairs(os.matchfiles(userProjectDir .. "/Plugins/*/*.teplugin")) do
        table.insert(allPlugins, p)
    end
end

for _, pluginDescriptor in ipairs(allPlugins) do
    local pluginDir = path.getdirectory(pluginDescriptor)
    local pluginName = path.getbasename(pluginDescriptor)
    local isShipping = string.find(pluginDir, "Plugins/Shipping") or string.find(pluginDir, "Plugins\\Shipping")
    local isProjectPlugin = userProjectDir and userProjectDir ~= "" and (string.find(path.getabsolute(pluginDir), userProjectDir, 1, true) == 1)

    if isProjectPlugin then
        group "Project/Plugins"
    elseif isShipping then
        group "Plugins/Shipping"
    else
        group "Plugins/Experimental"
    end

    local genOutDir = isProjectPlugin and (userProjectDir .. "/Artifacts/Generated/Reflection") or (wksRoot .. "/Artifacts/Generated/Reflection")
    local tehtCacheFile = isProjectPlugin and (userProjectDir .. "/Artifacts/Intermediate/TEHT/" .. pluginName .. ".teht_cache") or (wksRoot .. "/Artifacts/Intermediate/TEHT/" .. pluginName .. ".teht_cache")
    local pluginIncRoot = pluginDir
    if os.isdir(pluginDir .. "/src") then
        pluginIncRoot = pluginDir .. "/src"
    elseif os.isdir(pluginDir .. "/Include") then
        pluginIncRoot = pluginDir .. "/Include"
    elseif os.isdir(pluginDir .. "/Source") then
        pluginIncRoot = pluginDir .. "/Source"
    end
    local pluginScanDirs = {}
    for _, sub in ipairs({ "Include", "Source", "src" }) do
        local cand = pluginDir .. "/" .. sub
        if os.isdir(cand) then
            table.insert(pluginScanDirs, cand)
        end
    end
    if #pluginScanDirs == 0 then
        table.insert(pluginScanDirs, pluginDir)
    end
    local function buildTehtCmd(tehtExe, useBackslash)
        local function fmt(p)
            return useBackslash and p:gsub("/", "\\") or p
        end
        local cmd = '"' .. fmt(tehtExe) .. '" --root "' .. fmt(wksRoot) .. '" --module ' .. pluginName .. ' --include-root "' .. fmt(pluginIncRoot) .. '"'
        for _, sd in ipairs(pluginScanDirs) do
            cmd = cmd .. ' --scan "' .. fmt(sd) .. '"'
        end
        cmd = cmd .. ' --out-dir "' .. fmt(genOutDir) .. '" --cache "' .. fmt(tehtCacheFile) .. '"'
        return cmd
    end

    project(pluginName)
        kind "SharedLib"
        language "C++"
        cppdialect "C++20"
        staticruntime "off"

        -- Auto-generated plugin presence macros for cross-plugin #if defined(TE_HAS_PLUGIN_...)
        for _, otherPlugin in ipairs(allPlugins) do
            local pName = path.getbasename(otherPlugin)
            defines {
                "TE_PLUGIN_" .. pName .. "_ENABLED=1",
                "TE_HAS_PLUGIN_" .. string.upper(pName)
            }
        end

        if isProjectPlugin then
            targetdir (userProjectDir .. "/Artifacts/Bin/" .. outputdir .. "/Plugins/" .. pluginName)
            objdir (userProjectDir .. "/Artifacts/Intermediate/" .. outputdir .. "/Plugins/" .. pluginName)
        else
            targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/TimeEditor/Plugins/" .. pluginName)
            objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/Plugins/" .. pluginName)
        end

        files {
            pluginDir .. "/Include/**.h",
            pluginDir .. "/Include/**.hpp",
            pluginDir .. "/Source/**.cpp",
            pluginDir .. "/Source/**.h",
            pluginDir .. "/Source/**.hpp",
            pluginDir .. "/src/**.cpp",
            pluginDir .. "/src/**.hpp",
            pluginDir .. "/src/**.h",
            pluginDir .. "/*.cpp",
            pluginDir .. "/*.hpp",
            pluginDir .. "/*.h",
            genOutDir .. "/" .. pluginName .. ".gen.cpp"
        }

        includedirs {
            pluginDir,
            pluginDir .. "/Include",
            pluginDir .. "/Source",
            pluginDir .. "/src",
            (isProjectPlugin and (userProjectDir .. "/Artifacts/Generated") or (wksRoot .. "/Artifacts/Generated")),
            genOutDir,
            "%{IncludeDir.Engine_Source}",
            "%{IncludeDir.Engine_Runtime}",
            "%{IncludeDir.Engine_Framework}",
            "%{IncludeDir.Engine_Core}",
            "%{IncludeDir.Engine_Math}",
            "%{IncludeDir.Engine_RHI}",
            "%{IncludeDir.Engine_Renderer2D}",
            "%{IncludeDir.Engine_Physics}",
            "%{IncludeDir.Engine_Scripting}",
            "%{IncludeDir.Engine_Scene}",
            "%{IncludeDir.Engine_Testing}",
            "%{IncludeDir.Engine_UI}",
            "%{IncludeDir.Engine_Window}",
            "%{IncludeDir.Engine_Asset}",
            "%{IncludeDir.Engine_Input}",
            "%{IncludeDir.Engine_Gameplay}",
            "%{IncludeDir.Engine_App}",
            "%{IncludeDir.ThirdParty_Logger}",
            "%{IncludeDir.ThirdParty_ImGui}",
            "%{IncludeDir.ThirdParty_GLM}",
            "%{IncludeDir.ThirdParty_GLFW}",
            "%{IncludeDir.ThirdParty_GLAD}",
            "%{IncludeDir.ThirdParty_Velox}",
            "%{IncludeDir.ThirdParty_ForgeUI}"
        }

        externalincludedirs {
            "%{IncludeDir.ThirdParty_Logger}",
            "%{IncludeDir.ThirdParty_ImGui}",
            "%{IncludeDir.ThirdParty_GLM}",
            "%{IncludeDir.ThirdParty_GLFW}",
            "%{IncludeDir.ThirdParty_GLAD}",
            "%{IncludeDir.ThirdParty_Velox}",
            "%{IncludeDir.ThirdParty_ForgeUI}"
        }

        filter "action:vs*"
            libdirs {
                wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
                wksRoot .. "/ThirdParty/Customizable_Logger/build/lib/%{cfg.buildcfg}",
                wksRoot .. "/ThirdParty/GLFW/build/src",
                wksRoot .. "/ThirdParty/GLFW/build/src/%{cfg.buildcfg}",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Engine",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Velox"
            }
        filter "action:gmake* or action:xcode*"
            libdirs {
                wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
                wksRoot .. "/ThirdParty/GLFW/build/src",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Engine",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Velox"
            }
        filter {}

        links {
            "Engine",
            "Customizable_Logger",
            "Velox",
            "glfw3"
        }

        dependson { "Engine", "Logger", "Velox", "TEHT" }

        -- TEHT reflection codegen for plugin headers (non-destructive; emits <Plugin>.gen.cpp with TEHT_UnregisterModule_<Plugin>)
        filter { "system:windows", "action:vs*" }
            prebuildcommands {
                buildTehtCmd(wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/TEHT/TEHT.exe", true)
            }
        filter { "system:windows", "action:gmake*" }
            prebuildcommands {
                buildTehtCmd(wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/TEHT/TEHT.exe", false)
            }
        filter { "system:linux" }
            prebuildcommands {
                buildTehtCmd(wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/TEHT/TEHT", false)
            }
        filter { "system:macosx" }
            prebuildcommands {
                buildTehtCmd(wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/TEHT/TEHT", false)
            }
        filter {}

        filter "action:vs*"
            buildoptions { "/utf-8", "/FS", "/bigobj" }
        filter {}

        filter "system:windows"
            systemversion "latest"
            defines { "TE_PLATFORM_WINDOWS", "TE_BUILD_PLUGIN" }
            links { "ws2_32", "ole32", "uuid", "oleaut32" }

        filter "system:linux"
            defines { "TE_PLATFORM_LINUX", "TE_BUILD_PLUGIN" }
            links { "pthread", "dl" }

        filter "system:macosx"
            defines { "TE_PLATFORM_MACOS", "TE_BUILD_PLUGIN" }
            xcodebuildsettings {
                ["LD_DYLIB_INSTALL_NAME"] = "@rpath/" .. pluginName .. ".dylib"
            }
            links {
                "Cocoa.framework",
                "IOKit.framework",
                "CoreFoundation.framework",
                "CoreVideo.framework",
                "QuartzCore.framework"
            }
        filter {}

        filter { "system:windows", "action:vs*" }
            postbuildcommands {
                'xcopy /Y /Q "' .. pluginDir .. '\\*.teplugin" "$(OutDir)" > nul'
            }

        filter { "action:gmake*" }
            postbuildcommands {
                '{COPY} "' .. pluginDescriptor .. '" "%{cfg.targetdir}/"'
            }

        filter "configurations:Debug"
            defines { "TE_DEBUG", "TE_EDITOR" }
            symbols "On"

        filter "configurations:Release"
            defines { "TE_RELEASE", "TE_EDITOR" }
            optimize "On"

        filter "configurations:Dist"
            defines { "TE_DIST", "TE_PACKAGED" }
            optimize "On"
        filter {}

        -- Optional power-user dependency hook: Source/<PluginName>.lua
        local pluginCustomLua = pluginDir .. "/Source/" .. pluginName .. ".lua"
        if os.isfile(pluginCustomLua) then
            dofile(pluginCustomLua)
        end
end

-- ========== Optional Per-Project C++ Game Module (--project=<path>) ==========
if userProjectDir and userProjectDir ~= "" and os.isdir(userProjectDir .. "/Source") then
    local teprojFiles = os.matchfiles(userProjectDir .. "/*.teproj")
    local projName = (#teprojFiles > 0) and path.getbasename(teprojFiles[1]) or path.getname(userProjectDir)

    group "Project"
    project(projName)
        kind "SharedLib"
        language "C++"
        cppdialect "C++20"
        staticruntime "off"

        targetdir (userProjectDir .. "/Artifacts/Bin/" .. outputdir .. "/" .. projName)
        objdir (userProjectDir .. "/Artifacts/Intermediate/" .. outputdir .. "/" .. projName)

        files {
            userProjectDir .. "/Source/**.cpp",
            userProjectDir .. "/Source/**.h",
            userProjectDir .. "/Source/**.hpp",
            userProjectDir .. "/Artifacts/Generated/**.cpp"
        }

        includedirs {
            userProjectDir .. "/Source",
            userProjectDir .. "/Source/Include",
            userProjectDir .. "/Artifacts/Generated",
            "%{IncludeDir.Engine_Source}",
            "%{IncludeDir.Engine_Runtime}",
            "%{IncludeDir.Engine_Framework}",
            "%{IncludeDir.Engine_Core}",
            "%{IncludeDir.Engine_Math}",
            "%{IncludeDir.Engine_RHI}",
            "%{IncludeDir.Engine_Renderer2D}",
            "%{IncludeDir.Engine_Physics}",
            "%{IncludeDir.Engine_Scripting}",
            "%{IncludeDir.Engine_Scene}",
            "%{IncludeDir.Engine_Testing}",
            "%{IncludeDir.Engine_UI}",
            "%{IncludeDir.Engine_Window}",
            "%{IncludeDir.Engine_Asset}",
            "%{IncludeDir.Engine_Input}",
            "%{IncludeDir.Engine_Gameplay}",
            "%{IncludeDir.Engine_App}",
            "%{IncludeDir.ThirdParty_Logger}",
            "%{IncludeDir.ThirdParty_ImGui}",
            "%{IncludeDir.ThirdParty_GLM}",
            "%{IncludeDir.ThirdParty_GLFW}",
            "%{IncludeDir.ThirdParty_GLAD}",
            "%{IncludeDir.ThirdParty_Velox}",
            "%{IncludeDir.ThirdParty_ForgeUI}"
        }

        externalincludedirs {
            "%{IncludeDir.ThirdParty_Logger}",
            "%{IncludeDir.ThirdParty_ImGui}",
            "%{IncludeDir.ThirdParty_GLM}",
            "%{IncludeDir.ThirdParty_GLFW}",
            "%{IncludeDir.ThirdParty_GLAD}",
            "%{IncludeDir.ThirdParty_Velox}",
            "%{IncludeDir.ThirdParty_ForgeUI}"
        }

        filter "action:vs*"
            libdirs {
                wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
                wksRoot .. "/ThirdParty/Customizable_Logger/build/lib/%{cfg.buildcfg}",
                wksRoot .. "/ThirdParty/GLFW/build/src",
                wksRoot .. "/ThirdParty/GLFW/build/src/%{cfg.buildcfg}",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Engine",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Velox"
            }
        filter "action:gmake* or action:xcode*"
            libdirs {
                wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
                wksRoot .. "/ThirdParty/GLFW/build/src",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Engine",
                wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Velox"
            }
        filter {}

        links {
            "Engine",
            "Customizable_Logger",
            "Velox",
            "glfw3"
        }

        dependson { "Engine", "Logger", "Velox" }

        filter "action:vs*"
            buildoptions { "/utf-8", "/FS", "/bigobj" }
        filter {}

        filter "system:windows"
            systemversion "latest"
            defines { "TE_PLATFORM_WINDOWS", "TE_BUILD_PLUGIN", "TE_GAME_MODULE" }
            links { "ws2_32", "ole32", "uuid", "oleaut32" }

        filter "system:linux"
            defines { "TE_PLATFORM_LINUX", "TE_BUILD_PLUGIN", "TE_GAME_MODULE" }
            links { "pthread", "dl" }

        filter "system:macosx"
            defines { "TE_PLATFORM_MACOS", "TE_BUILD_PLUGIN", "TE_GAME_MODULE" }
            xcodebuildsettings {
                ["LD_DYLIB_INSTALL_NAME"] = "@rpath/" .. projName .. ".dylib"
            }
            links {
                "Cocoa.framework",
                "IOKit.framework",
                "CoreFoundation.framework",
                "CoreVideo.framework",
                "QuartzCore.framework"
            }
        filter {}

        filter "configurations:Debug"
            defines { "TE_DEBUG", "TE_EDITOR" }
            symbols "On"

        filter "configurations:Release"
            defines { "TE_RELEASE", "TE_EDITOR" }
            optimize "On"

        filter "configurations:Dist"
            defines { "TE_DIST", "TE_PACKAGED" }
            optimize "On"
        filter {}

        -- Optional power-user dependency hook: Source/<ProjectName>.lua
        local projCustomLua = userProjectDir .. "/Source/" .. projName .. ".lua"
        if os.isfile(projCustomLua) then
            dofile(projCustomLua)
        end
end

group ""

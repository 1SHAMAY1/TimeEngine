-- ==============================================================================
-- TopDownTemplate Standalone Game Premake5 Configuration
-- ==============================================================================

local engineRoot = path.getabsolute("../../..")
local customToolset = os.getenv("PlatformToolset") or "v145"

workspace "TopDownTemplate"
    location "Artifacts/Intermediate/ProjectFiles/vs2022"
    cppdialect "C++20"
    architecture "x64"
    startproject "TopDownTemplate"

    configurations { "Debug", "Release" }

    filter { "system:windows", "action:vs*" }
        if customToolset and customToolset ~= "" then
            toolset(customToolset)
        end
        buildoptions { "/FS", "/bigobj", "/MP4" }
    filter {}

project "TopDownTemplate"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    targetdir "Bin/%{cfg.buildcfg}"
    objdir "Artifacts/Intermediate/%{cfg.buildcfg}"
    debugdir "Bin/%{cfg.buildcfg}"

    files {
        "Source/**.hpp",
        "Source/**.cpp"
    }

    includedirs {
        "Source",
        engineRoot .. "/Engine/Source",
        engineRoot .. "/Engine/Source/Runtime",
        engineRoot .. "/Engine/Source/Framework",
        engineRoot .. "/Engine/Source/Runtime/Core/Include",
        engineRoot .. "/Engine/Source/Runtime/Math/Include",
        engineRoot .. "/Engine/Source/Runtime/RHI/Include",
        engineRoot .. "/Engine/Source/Runtime/Renderer2D/Include",
        engineRoot .. "/Engine/Source/Runtime/Physics/Include",
        engineRoot .. "/Engine/Source/Runtime/Scripting/Include",
        engineRoot .. "/Engine/Source/Runtime/Scene/Include",
        engineRoot .. "/Engine/Source/Runtime/Testing/Include",
        engineRoot .. "/Engine/Source/Runtime/UI/Include",
        engineRoot .. "/Engine/Source/Runtime/Window/Include",
        engineRoot .. "/Engine/Source/Runtime/Network/Include",
        engineRoot .. "/Engine/Source/Framework/Gameplay/Include",
        engineRoot .. "/Engine/Source/Framework/Input/Include",
        engineRoot .. "/Engine/Source/Framework/Application/Include",
        engineRoot .. "/Engine/Source/Framework/Asset/Include",
        engineRoot .. "/Engine/Source/Framework/VCS/Include",
        engineRoot .. "/ThirdParty/Customizable_Logger/Include",
        engineRoot .. "/ThirdParty/GLFW/glfw/include",
        engineRoot .. "/ThirdParty/GLM",
        engineRoot .. "/ThirdParty/IMGUI/ImGui",
        engineRoot .. "/ThirdParty/Velox/include",
        engineRoot .. "/ThirdParty/ForgeUI/include"
    }

    libdirs {
        engineRoot .. "/Artifacts/Bin/%{cfg.buildcfg}-windows-x86_64-v145/Engine",
        engineRoot .. "/Artifacts/Bin/%{cfg.buildcfg}-windows-x86_64-v145/Velox",
        engineRoot .. "/Artifacts/Bin/%{cfg.buildcfg}-windows-x86_64-v143/Engine",
        engineRoot .. "/Artifacts/Bin/%{cfg.buildcfg}-windows-x86_64-v143/Velox",
        engineRoot .. "/ThirdParty/Customizable_Logger/build/lib",
        engineRoot .. "/ThirdParty/Customizable_Logger/build/lib/%{cfg.buildcfg}",
        engineRoot .. "/ThirdParty/GLFW/build/src",
        engineRoot .. "/ThirdParty/GLFW/build/src/%{cfg.buildcfg}"
    }

    links {
        "Engine",
        "Velox",
        "Customizable_Logger",
        "glfw3",
        "opengl32",
        "gdi32",
        "user32",
        "shell32",
        "dwmapi",
        "dbghelp"
    }

    defines {
        "TE_STANDALONE",
        "TE_PLATFORM_WINDOWS",
        "TE_TARGET_API_OPENGL"
    }


    filter "system:windows"
        postbuildcommands {
            'if exist "' .. engineRoot .. '\\Artifacts\\Bin\\%{cfg.buildcfg}-windows-x86_64-' .. string.lower(customToolset) .. '\\Engine\\Engine.dll" xcopy /Y /Q /D "' .. engineRoot .. '\\Artifacts\\Bin\\%{cfg.buildcfg}-windows-x86_64-' .. string.lower(customToolset) .. '\\Engine\\Engine.dll" "$(OutDir)" > nul',
            'if exist "' .. engineRoot .. '\\Artifacts\\Bin\\%{cfg.buildcfg}-windows-x86_64-' .. string.lower(customToolset) .. '\\Velox\\Velox.dll" xcopy /Y /Q /D "' .. engineRoot .. '\\Artifacts\\Bin\\%{cfg.buildcfg}-windows-x86_64-' .. string.lower(customToolset) .. '\\Velox\\Velox.dll" "$(OutDir)" > nul'
        }

    filter "configurations:Debug"
        defines { "TE_DEBUG" }
        runtime "Debug"
        symbols "On"

    filter "configurations:Release"
        defines { "TE_RELEASE" }
        runtime "Release"
        optimize "On"

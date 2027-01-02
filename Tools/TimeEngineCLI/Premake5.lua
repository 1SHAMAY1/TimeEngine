-- ========== TimeEngineCLI (Headless CLI Tool) ==========
local generatedDir = wksRoot .. "/Artifacts/Intermediate/ProjectFiles/" .. (_ACTION or "vs2022")

group "Tools"
project "TimeEngineCLI"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    staticruntime "off"
    targetname "TimeEngineCLI"

    -- Share TimeEditor's binary directory so Engine.dll, Plugins/, and TimeEngineCLI.bat work with zero duplication.
    targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/TimeEditor")
    objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/TimeEngineCLI")

    defines {
        "TE_HEADLESS",
        "TE_CLI_TOOL"
    }

    files {
        "**.h",
        "**.hpp",
        "**.cpp"
    }

    filter { "system:windows", "action:vs*" }
        files { generatedDir .. "/TimeEditor.rc" }
    filter {}

    includedirs {
        ".",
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
        "%{IncludeDir.Engine_Network}",
        "%{IncludeDir.Engine_Asset}",
        "%{IncludeDir.Engine_Input}",
        "%{IncludeDir.Engine_Gameplay}",
        "%{IncludeDir.Engine_App}",
        "%{IncludeDir.Engine_VCS}",
        "%{IncludeDir.ThirdParty_Logger}",
        "%{IncludeDir.ThirdParty_GLM}",
        "%{IncludeDir.ThirdParty_GLFW}",
        "%{IncludeDir.ThirdParty_Velox}"
    }

    links {
        "Engine",
        "Customizable_Logger"
    }

    dependson { "Engine", "Logger" }

    filter "action:vs*"
        libdirs {
            wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
            wksRoot .. "/ThirdParty/Customizable_Logger/build/lib/%{cfg.buildcfg}",
            wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Engine"
        }
        buildoptions { "/utf-8" }
    filter "action:gmake* or action:xcode*"
        libdirs {
            wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
            wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/Engine"
        }
    filter {}

    filter "system:windows"
        systemversion "latest"
        defines { "TE_PLATFORM_WINDOWS" }
        links { "gdi32", "comdlg32", "ole32", "uuid", "dwmapi" }

    filter "system:linux"
        defines { "TE_PLATFORM_LINUX" }
        links { "pthread", "dl" }

    filter "system:macosx"
        defines { "TE_PLATFORM_MACOS" }
        links {
            "Cocoa.framework",
            "IOKit.framework",
            "CoreFoundation.framework",
            "CoreVideo.framework",
            "QuartzCore.framework"
        }
    filter {}

    filter "configurations:Debug"
        defines { "TE_DEBUG" }
        symbols "On"

    filter "configurations:Release"
        defines { "TE_RELEASE" }
        optimize "On"

    filter "configurations:Dist"
        defines { "TE_DIST", "TE_PACKAGED", "TE_MINIMIZED" }
        optimize "On"

group ""

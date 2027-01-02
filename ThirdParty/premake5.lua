-- ========== ThirdParty Projects ==========

group "ThirdParty"
    project "Velox"
        kind "SharedLib"
        language "C++"
        cppdialect "C++20"
        staticruntime "off"

        targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/%{prj.name}")
        objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/%{prj.name}")

        filter "system:windows"
            disablewarnings { "4267" }
        filter {}

        filter "architecture:x86_64"
            vectorextensions "AVX"
        filter {}

        filter "system:macosx"
            xcodebuildsettings {
                ["LD_DYLIB_INSTALL_NAME"] = "@rpath/libVelox.dylib"
            }
        filter {}

        files {
            "Velox/include/velox/**.h",
            "Velox/src/core/**.cpp",
            "Velox/src/core/**.h",
            "Velox/src/math/**.cpp",
            "Velox/src/math/**.h",
            "Velox/src/physics/**.cpp",
            "Velox/src/physics/**.h",
            "Velox/src/physics3d/**.cpp",
            "Velox/src/physics3d/**.h",
            "Velox/src/api/**.cpp",
            "Velox/src/api/**.h"
        }

        externalincludedirs {
            "Velox/include",
            "Velox/src",
            "Velox/src/core",
            "Velox/src/math",
            "Velox/src/physics",
            "Velox/src/physics3d",
            "Velox/src/api"
        }

        filter "system:windows"
            systemversion "latest"
            defines {
                "WIN32",
                "VELOX_EXPORTS"
            }

        filter "system:linux"
            defines { "VELOX_EXPORTS" }
            links { "pthread" }

        filter "system:macosx"
            defines { "VELOX_EXPORTS" }
        filter {}

        filter { "system:windows", "action:vs*" }
            postbuildcommands {
                'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\Velox\\Velox.dll" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul',
                'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\Velox\\Velox.lib" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul'
            }

        filter { "system:windows", "action:gmake*" }
            postbuildcommands {
                '{COPY} "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/Velox/Velox.dll" "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TimeEditor/"',
                '{COPY} "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/Velox/Velox.lib" "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TimeEditor/"'
            }

        filter "configurations:Debug"
            symbols "On"

        filter "configurations:Release"
            optimize "On"

        filter "configurations:Dist"
            optimize "On"
        filter {}

    project "Logger"
        kind "Utility"
        language "C++"
        files { }
        includedirs { "%{IncludeDir.ThirdParty_Logger}" }

    project "ForgeUI"
        kind "StaticLib"
        language "C++"
        cppdialect "C++20"
        staticruntime "off"

        targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/%{prj.name}")
        objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/%{prj.name}")

        files {
            "ForgeUI/include/**.h",
            "ForgeUI/src/**.cpp",
            "ForgeUI/src/**.h"
        }

        defines {
            "FORGE_HAS_MULTI_VIEWPORT=0",
            "FORGE_HAS_VULKAN=0"
        }

        -- Vulkan backend requires volk + precompiled SPIR-V (Option A: disabled until ForgeUI follow-up)
        removefiles { "ForgeUI/src/Backend/ForgeBackend_Vulkan.cpp" }

        local gapi = _OPTIONS["graphics-api"] or "all"

        if gapi ~= "opengl" and gapi ~= "opengles" and gapi ~= "all" then
            removefiles { "ForgeUI/src/Backend/ForgeBackend_OpenGL.cpp" }
        else
            defines { "FORGE_HAS_OPENGL=1" }
        end

        filter "system:windows"
            systemversion "latest"
            defines { "WIN32", "_CRT_SECURE_NO_WARNINGS" }
            if gapi == "dx11" or gapi == "all" then
                defines { "FORGE_HAS_DX11=1" }
            else
                removefiles { "ForgeUI/src/Backend/ForgeBackend_DX11.cpp" }
            end

        filter "system:not windows"
            removefiles { "ForgeUI/src/Backend/ForgeBackend_DX11.cpp" }

        filter "system:macosx"
            if gapi == "metal" or gapi == "all" then
                files { "ForgeUI/src/Backend/ForgeBackend_Metal.mm" }
                defines { "FORGE_HAS_METAL=1" }
            end

        filter { "system:macosx", "files:**.mm" }
            buildoptions { "-fobjc-arc" }

        filter {}

        includedirs {
            "%{IncludeDir.ThirdParty_ForgeUI}",
            "%{IncludeDir.ThirdParty_GLAD}",
            "%{IncludeDir.ThirdParty_GLFW}"
        }

        externalincludedirs {
            "%{IncludeDir.ThirdParty_ForgeUI}",
            "%{IncludeDir.ThirdParty_GLAD}",
            "%{IncludeDir.ThirdParty_GLFW}"
        }

        filter "configurations:Debug"
            symbols "On"

        filter "configurations:Release"
            optimize "On"

        filter "configurations:Dist"
            optimize "On"
        filter {}

    project "openh264"
        kind "StaticLib"
        language "C++"
        cppdialect "C++20"
        staticruntime "off"
        warnings "Off"

        targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/%{prj.name}")
        objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/%{prj.name}")

        files {
            "openh264/codec/common/src/**.cpp",
            "openh264/codec/common/inc/**.h",
            "openh264/codec/processing/src/**.cpp",
            "openh264/codec/processing/src/**.h",
            "openh264/codec/processing/interface/**.h",
            "openh264/codec/encoder/core/src/**.cpp",
            "openh264/codec/encoder/core/inc/**.h",
            "openh264/codec/encoder/plus/src/**.cpp",
            "openh264/codec/encoder/plus/inc/**.h",
            "openh264/codec/api/**.h"
        }

        removefiles {
            "openh264/codec/**/x86/**",
            "openh264/codec/**/arm/**",
            "openh264/codec/**/arm64/**",
            "openh264/codec/**/mips/**",
            "openh264/codec/**/loongarch/**"
        }

        includedirs {
            "openh264/codec/api",
            "openh264/codec/api/wels",
            "openh264/codec/common/inc",
            "openh264/codec/processing/interface",
            "openh264/codec/processing/src/common",
            "openh264/codec/processing/src/adaptivequantization",
            "openh264/codec/processing/src/downsample",
            "openh264/codec/processing/src/scrolldetection",
            "openh264/codec/processing/src/vaacalc",
            "openh264/codec/encoder/core/inc",
            "openh264/codec/encoder/plus/inc"
        }

        externalincludedirs {
            "openh264/codec/api",
            "openh264/codec/api/wels",
            "openh264/codec/common/inc",
            "openh264/codec/processing/interface",
            "openh264/codec/processing/src/common",
            "openh264/codec/processing/src/adaptivequantization",
            "openh264/codec/processing/src/downsample",
            "openh264/codec/processing/src/scrolldetection",
            "openh264/codec/processing/src/vaacalc",
            "openh264/codec/encoder/core/inc",
            "openh264/codec/encoder/plus/inc"
        }

        defines { "NO_DYNAMIC_VP", "HAVE_CACHE_LINE_ALIGN" }

        filter "system:windows"
            systemversion "latest"
            defines { "WIN32", "_CRT_SECURE_NO_WARNINGS", "WELS_DLL_EXPORT" }

        filter "system:linux or macosx"
            defines { "UNIX" }
            links { "pthread" }
            removefiles { "openh264/codec/encoder/plus/src/DllEntry.cpp" }

        filter "configurations:Debug"
            symbols "On"

        filter "configurations:Release"
            optimize "On"

        filter "configurations:Dist"
            optimize "On"
        filter {}

group ""

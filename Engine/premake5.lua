-- ========== Engine Project ==========

group "Engine"
project "Engine"
    kind "SharedLib"
    language "C++"
    cppdialect "C++20"
    staticruntime "off"

    targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/%{prj.name}")
    objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/%{prj.name}")

    filter "action:vs*"
        pchheader "PreRequisites.h"
        pchsource "Source/Runtime/Core/Source/PreRequisites.cpp"
    filter "action:xcode*"
        pchheader (wksRoot .. "/Engine/Source/Runtime/Core/Include/PreRequisites.h")
    filter "action:gmake*"
        pchheader "PreRequisites.h"
        pchsource "Source/Runtime/Core/Source/PreRequisites.cpp"
    filter {}


    filter "system:macosx"
        xcodebuildsettings {
            ["LD_DYLIB_INSTALL_NAME"] = "@rpath/libEngine.dylib"
        }
        buildoptions { "-fobjc-arc" }
        files {
            "Source/**.mm",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_metal.mm",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_metal.h"
        }
    filter {}

    files {
        -- Core Runtime Subsystems
        "Source/Runtime/**.h",
        "Source/Runtime/**.hpp",
        "Source/Runtime/**.cpp",

        -- Framework Subsystems
        "Source/Framework/**.h",
        "Source/Framework/**.hpp",
        "Source/Framework/**.cpp",

        -- Auto-generated reflection (TEHT)
        wksRoot .. "/Artifacts/Generated/Reflection/Engine.gen.cpp",

        -- ThirdParty Glue
        wksRoot .. "/ThirdParty/GLAD/src/glad.c",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/*.cpp",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/*.h",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_glfw.cpp",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_glfw.h",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_opengl3.cpp",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_opengl3.h",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.cpp",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.h",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.cpp",
        wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.h",
        wksRoot .. "/ThirdParty/volk/volk.c",
        wksRoot .. "/ThirdParty/md4c/src/md4c.c",
        wksRoot .. "/ThirdParty/md4c/src/md4c.h",
        wksRoot .. "/ThirdParty/md4c/src/entity.c",
        wksRoot .. "/ThirdParty/md4c/src/entity.h"
    }

    filter "files:**.c"
        flags { "NoPCH" }
    filter { "system:macosx", "action:xcode*", "files:**.c" }
        buildoptions { "-x c++" }
    filter "files:**.mm"
        flags { "NoPCH" }
    filter "files:**/ThirdParty/**"
        flags { "NoPCH" }
    filter {}

    -- Platform-specific exclusions
    filter "system:not windows"
        removefiles {
            "Source/Runtime/RHI/Source/Backends/DirectX11/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiDX11Backend.*",
            "Source/Runtime/Core/Source/Platform/Windows/**",
            "Source/Runtime/Window/Source/WindowsWindow.cpp",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.cpp",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.h",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_win32.cpp",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_win32.h"
        }
    filter {}

    filter "system:not linux"
        removefiles {
            "Source/Runtime/Core/Source/Platform/Linux/**",
            "Source/Runtime/Window/Source/LinuxWindow.cpp"
        }
    filter {}

    filter "system:not macosx"
        removefiles {
            "Source/Runtime/Core/Source/Platform/Mac/**",
            "Source/Runtime/RHI/Source/Backends/Metal/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiMetalBackend.*",
            "Source/**.mm",
            "Source/Runtime/Window/Source/MacWindow.cpp"
        }
    filter {}

    filter "system:macosx"
        removefiles {
            "Source/Runtime/RHI/Source/Backends/OpenGLES/**",
            "Source/Runtime/RHI/Source/Backends/Vulkan/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLESBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiVulkanBackend.*",
            "Source/Runtime/UI/Source/ForgeUI/**",
            wksRoot .. "/ThirdParty/volk/**",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.*"
        }
    filter {}

    -- Targeted Graphics API Custom Filtering (--graphics-api=dx11/opengl/vulkan/opengles/metal/all)
    local targetAPI = _OPTIONS["graphics-api"] or "all"
    if targetAPI == "dx11" then
        defines { "TE_TARGET_API_DX11" }
        removefiles {
            "Source/Runtime/RHI/Source/Backends/OpenGL/**",
            "Source/Runtime/RHI/Source/Backends/OpenGLES/**",
            "Source/Runtime/RHI/Source/Backends/Vulkan/**",
            "Source/Runtime/RHI/Source/Backends/Metal/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGL/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGLES/**",
            "Source/Runtime/RHI/Include/Renderer/Vulkan/**",
            "Source/Runtime/RHI/Include/Renderer/Metal/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLESBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiVulkanBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiMetalBackend.*",
            wksRoot .. "/ThirdParty/GLAD/src/glad.c",
            wksRoot .. "/ThirdParty/volk/volk.c",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_opengl3.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_metal.*"
        }
    elseif targetAPI == "opengl" then
        defines { "TE_TARGET_API_OPENGL" }
        removefiles {
            "Source/Runtime/RHI/Source/Backends/DirectX11/**",
            "Source/Runtime/RHI/Source/Backends/OpenGLES/**",
            "Source/Runtime/RHI/Source/Backends/Vulkan/**",
            "Source/Runtime/RHI/Source/Backends/Metal/**",
            "Source/Runtime/RHI/Include/Renderer/DirectX11/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGLES/**",
            "Source/Runtime/RHI/Include/Renderer/Vulkan/**",
            "Source/Runtime/RHI/Include/Renderer/Metal/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiDX11Backend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLESBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiVulkanBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiMetalBackend.*",
            wksRoot .. "/ThirdParty/volk/volk.c",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_metal.*"
        }
    elseif targetAPI == "vulkan" then
        defines { "TE_TARGET_API_VULKAN", "IMGUI_IMPL_VULKAN_USE_VOLK" }
        removefiles {
            "Source/Runtime/RHI/Source/Backends/DirectX11/**",
            "Source/Runtime/RHI/Source/Backends/OpenGL/**",
            "Source/Runtime/RHI/Source/Backends/OpenGLES/**",
            "Source/Runtime/RHI/Source/Backends/Metal/**",
            "Source/Runtime/RHI/Include/Renderer/DirectX11/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGL/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGLES/**",
            "Source/Runtime/RHI/Include/Renderer/Metal/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiDX11Backend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLESBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiMetalBackend.*",
            wksRoot .. "/ThirdParty/GLAD/src/glad.c",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_opengl3.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_metal.*"
        }
    elseif targetAPI == "opengles" then
        defines { "TE_TARGET_API_OPENGLES" }
        removefiles {
            "Source/Runtime/RHI/Source/Backends/DirectX11/**",
            "Source/Runtime/RHI/Source/Backends/OpenGL/**",
            "Source/Runtime/RHI/Source/Backends/Vulkan/**",
            "Source/Runtime/RHI/Source/Backends/Metal/**",
            "Source/Runtime/RHI/Include/Renderer/DirectX11/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGL/**",
            "Source/Runtime/RHI/Include/Renderer/Vulkan/**",
            "Source/Runtime/RHI/Include/Renderer/Metal/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiDX11Backend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiVulkanBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiMetalBackend.*",
            wksRoot .. "/ThirdParty/GLAD/src/glad.c",
            wksRoot .. "/ThirdParty/volk/volk.c",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_metal.*"
        }
    elseif targetAPI == "metal" then
        defines { "TE_TARGET_API_METAL" }
        removefiles {
            "Source/Runtime/RHI/Source/Backends/DirectX11/**",
            "Source/Runtime/RHI/Source/Backends/OpenGL/**",
            "Source/Runtime/RHI/Source/Backends/OpenGLES/**",
            "Source/Runtime/RHI/Source/Backends/Vulkan/**",
            "Source/Runtime/RHI/Include/Renderer/DirectX11/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGL/**",
            "Source/Runtime/RHI/Include/Renderer/OpenGLES/**",
            "Source/Runtime/RHI/Include/Renderer/Vulkan/**",
            "Source/Runtime/UI/Source/ImGui/ImGuiDX11Backend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiOpenGLESBackend.*",
            "Source/Runtime/UI/Source/ImGui/ImGuiVulkanBackend.*",
            wksRoot .. "/ThirdParty/GLAD/src/glad.c",
            wksRoot .. "/ThirdParty/volk/volk.c",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_dx11.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_opengl3.*",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/backends/imgui_impl_vulkan.*"
        }
    end

    includedirs {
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
        "%{IncludeDir.Engine_Framework}",
        "%{IncludeDir.Engine_Asset}",
        "%{IncludeDir.Engine_Input}",
        "%{IncludeDir.Engine_Gameplay}",
        "%{IncludeDir.Engine_App}",
        "%{IncludeDir.Engine_VCS}",
        "%{IncludeDir.ThirdParty_ImGui}",
        "%{IncludeDir.ThirdParty_ForgeUI}",
        "%{IncludeDir.ThirdParty_Logger}",
        "%{IncludeDir.ThirdParty_GLFW}",
        "%{IncludeDir.ThirdParty_GLAD}",
        "%{IncludeDir.ThirdParty_GLM}",
        "%{IncludeDir.ThirdParty_stb}",
        "%{IncludeDir.ThirdParty_Velox}",
        "%{IncludeDir.ThirdParty_Vulkan}",
        "%{IncludeDir.ThirdParty_volk}",
        "%{IncludeDir.ThirdParty_OpenGLES}",
        "%{IncludeDir.ThirdParty_miniaudio}",
        "%{IncludeDir.ThirdParty_md4c}",
        wksRoot .. "/ThirdParty/minimp4",
        wksRoot .. "/ThirdParty/openh264/codec/api"
    }

    defines { "TE_HAS_OPENH264_MP4" }

    externalincludedirs {
        "%{IncludeDir.ThirdParty_ImGui}",
        "%{IncludeDir.ThirdParty_ForgeUI}",
        "%{IncludeDir.ThirdParty_Logger}",
        "%{IncludeDir.ThirdParty_GLFW}",
        "%{IncludeDir.ThirdParty_GLAD}",
        "%{IncludeDir.ThirdParty_GLM}",
        "%{IncludeDir.ThirdParty_stb}",
        "%{IncludeDir.ThirdParty_Velox}",
        "%{IncludeDir.ThirdParty_Vulkan}",
        "%{IncludeDir.ThirdParty_md4c}",
        wksRoot .. "/ThirdParty/minimp4",
        wksRoot .. "/ThirdParty/openh264/codec/api",
        "%{IncludeDir.ThirdParty_volk}",
        "%{IncludeDir.ThirdParty_OpenGLES}",
        "%{IncludeDir.ThirdParty_miniaudio}"
    }

    filter "action:vs*"
        libdirs {
            wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
            wksRoot .. "/ThirdParty/Customizable_Logger/build/lib/%{cfg.buildcfg}",
            wksRoot .. "/ThirdParty/GLFW/build/src",
            wksRoot .. "/ThirdParty/GLFW/build/src/%{cfg.buildcfg}"
        }
    filter "action:gmake* or action:xcode*"
        libdirs {
            wksRoot .. "/ThirdParty/Customizable_Logger/build/lib",
            wksRoot .. "/ThirdParty/GLFW/build/src"
        }
    filter {}

    links {
        "Customizable_Logger",
        "Velox",
        "glfw3",
        "openh264"
    }

    local uiBackend = _OPTIONS["ui-backend"] or "all"
    if uiBackend == "imgui" then
        defines { "TE_TARGET_UI_IMGUI" }
        removefiles {
            "Source/Runtime/UI/Source/ForgeUI/**"
        }
    elseif uiBackend == "forgeui" then
        defines { "TE_TARGET_UI_FORGEUI" }
        removefiles {
            "Source/Runtime/UI/Source/ImGui/**",
            wksRoot .. "/ThirdParty/IMGUI/ImGui/**"
        }
    end

    filter "system:not macosx"
        if uiBackend ~= "imgui" then
            links { "ForgeUI" }
            dependson { "ForgeUI" }
        end
    filter {}


    filter "system:linux"
        defines { "TE_PLATFORM_LINUX", "TE_BUILD_DLL" }
        links { "GL", "pthread", "dl" }
    filter "system:macosx"
        defines { "TE_PLATFORM_MACOS", "TE_BUILD_DLL" }
        links {
            "Cocoa.framework",
            "IOKit.framework",
            "CoreFoundation.framework",
            "CoreVideo.framework",
            "QuartzCore.framework",
            "Metal.framework"
        }
    filter {}

    dependson { "Logger", "Velox", "TEHT" }

    filter "action:vs*"
        buildoptions { "/utf-8", "/FS", "/bigobj" }
    filter { "system:windows", "action:gmake*" }
        buildoptions { "-Wa,-mbig-obj" }
    filter {}

    -- TEHT reflection codegen + Master rule checker run before Engine compiles
    filter { "system:windows", "action:vs*" }
        prebuildcommands {
            '"' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TEHT\\TEHT.exe" --root "' .. wksRoot:gsub("/", "\\") .. '" --module Engine --include-root "' .. wksRoot:gsub("/", "\\") .. '\\Engine\\Source" --scan "' .. wksRoot:gsub("/", "\\") .. '\\Engine\\Source\\Runtime" --scan "' .. wksRoot:gsub("/", "\\") .. '\\Engine\\Source\\Framework" --out-dir "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Generated\\Reflection" --cache "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Intermediate\\TEHT\\Engine.teht_cache"',
            '"' .. wksRoot:gsub("/", "\\") .. '\\ThirdParty\\Premake\\Windows\\premake5.exe" --file="' .. wksRoot:gsub("/", "\\") .. '\\Premake5.lua" check-rules'
        }
    filter { "system:windows", "action:gmake*" }
        prebuildcommands {
            '"' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TEHT/TEHT.exe" --root "' .. wksRoot .. '" --module Engine --include-root "' .. wksRoot .. '/Engine/Source" --scan "' .. wksRoot .. '/Engine/Source/Runtime" --scan "' .. wksRoot .. '/Engine/Source/Framework" --out-dir "' .. wksRoot .. '/Artifacts/Generated/Reflection" --cache "' .. wksRoot .. '/Artifacts/Intermediate/TEHT/Engine.teht_cache"',
            '"' .. wksRoot .. '/ThirdParty/Premake/Windows/premake5.exe" --file="' .. wksRoot .. '/Premake5.lua" check-rules'
        }
    filter { "system:linux" }
        prebuildcommands {
            '"' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TEHT/TEHT" --root "' .. wksRoot .. '" --module Engine --include-root "' .. wksRoot .. '/Engine/Source" --scan "' .. wksRoot .. '/Engine/Source/Runtime" --scan "' .. wksRoot .. '/Engine/Source/Framework" --out-dir "' .. wksRoot .. '/Artifacts/Generated/Reflection" --cache "' .. wksRoot .. '/Artifacts/Intermediate/TEHT/Engine.teht_cache"',
            '"' .. wksRoot .. '/ThirdParty/Premake/Linux/premake5" --file="' .. wksRoot .. '/Premake5.lua" check-rules'
        }
    filter { "system:macosx" }
        prebuildcommands {
            '"' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TEHT/TEHT" --root "' .. wksRoot .. '" --module Engine --include-root "' .. wksRoot .. '/Engine/Source" --scan "' .. wksRoot .. '/Engine/Source/Runtime" --scan "' .. wksRoot .. '/Engine/Source/Framework" --out-dir "' .. wksRoot .. '/Artifacts/Generated/Reflection" --cache "' .. wksRoot .. '/Artifacts/Intermediate/TEHT/Engine.teht_cache"',
            '"' .. wksRoot .. '/ThirdParty/Premake/Mac/premake5" --file="' .. wksRoot .. '/Premake5.lua" check-rules'
        }
    filter {}

    filter "system:windows"
        systemversion "latest"
        defines {
            "TE_PLATFORM_WINDOWS",
            "TE_BUILD_DLL"
        }
        links {
            "gdi32",
            "comdlg32",
            "ole32",
            "uuid",
            "pdh",
            "ws2_32",
            "dwmapi"
        }
    filter {}

    if targetAPI == "all" or targetAPI == "opengl" then
        defines { "IMGUI_IMPL_OPENGL_LOADER_GLAD" }
        filter "system:windows"
            links { "opengl32" }
        filter {}
    end

    if targetAPI == "all" or targetAPI == "opengles" then
        if targetAPI == "opengles" then
            defines { "IMGUI_IMPL_OPENGL_ES3" }
        end
        filter "system:windows"
            includedirs { wksRoot .. "/ThirdParty/ANGLE/angle-x64/include" }
            libdirs { wksRoot .. "/ThirdParty/ANGLE/angle-x64/lib" }
            postbuildcommands {
                'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\ThirdParty\\ANGLE\\angle-x64\\bin\\libEGL.dll" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul',
                'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\ThirdParty\\ANGLE\\angle-x64\\bin\\libGLESv2.dll" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul',
                'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\ThirdParty\\ANGLE\\angle-x64\\bin\\d3dcompiler_47.dll" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul'
            }
        filter { "system:windows", "action:not gmake*" }
            links { "libEGL.dll.lib", "libGLESv2.dll.lib" }
        filter { "system:windows", "action:gmake*" }
            links { ":libEGL.dll.lib", ":libGLESv2.dll.lib" }
        filter "system:linux"
            links { "EGL", "GLESv2" }
        filter {}
    end

    if targetAPI == "all" or targetAPI == "dx11" then
        filter "system:windows"
            links {
                "d3d11",
                "dxgi",
                "d3dcompiler",
                "dxguid"
            }
        filter {}
    end

    filter { "system:windows", "action:vs*" }
        postbuildcommands {
            'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\Engine\\Engine.dll" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul',
            'xcopy /Y /Q "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\Engine\\Engine.lib" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul'
        }

    filter { "system:windows", "action:gmake*" }
        postbuildcommands {
            '{COPY} "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/Engine/Engine.dll" "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TimeEditor/"',
            '{COPY} "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/Engine/Engine.lib" "' .. wksRoot .. '/Artifacts/Bin/' .. outputdir .. '/TimeEditor/"',
            'cmd /v:on /c "set _MINGW_BIN=& for /f "delims=" %%F in (\'where g++.exe 2^>nul\') do if not defined _MINGW_BIN (set _MINGW_BIN=%%~dpF& for %%D in (libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll) do if exist "%%~dpF%%D" xcopy /Y /Q "%%~dpF%%D" "' .. wksRoot:gsub("/", "\\") .. '\\Artifacts\\Bin\\' .. outputdir .. '\\TimeEditor\\" > nul)"'
        }

    filter "configurations:Debug"
        defines { "TE_DEBUG", "TE_EDITOR" }
        symbols "On"

    filter "configurations:Release"
        defines { "TE_RELEASE", "TE_EDITOR" }
        optimize "On"

    filter "configurations:Dist"
        defines { "TE_DIST", "TE_PACKAGED", "TE_MINIMIZED" }
        optimize "On"
        
    filter "system:windows"
        icon (wksRoot .. "/Resources/Branding/TimeEngineIcon.ico")
    filter {}

group ""

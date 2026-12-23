-- ========== Common Toolset, Include Directories & Workspace Configuration ==========

wksRoot = path.getabsolute(_MAIN_SCRIPT_DIR or _WORKING_DIR or "."):gsub("\\", "/")

local actionName = _ACTION or "build"
local customToolset = os.getenv("PlatformToolset") or ""
local toolsetSuffix = (customToolset ~= "") and ("-" .. string.lower(customToolset)) or ("-" .. actionName)
outputdir = "%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}" .. toolsetSuffix

filter { "system:windows", "action:vs*" }
    if customToolset and customToolset ~= "" then
        toolset(customToolset)
    end

    local numProcs = tonumber(os.getenv("NUMBER_OF_PROCESSORS")) or 4
    local safeProcs = math.min(4, math.max(1, math.floor(numProcs / 4)))
    if customToolset == "ClangCL" then
        buildoptions { "/FC", "-gcodeview", "-gcodeview-ghash", "-Wno-unused-command-line-argument" }
        disablewarnings { "4251", "4275" }
    else
        buildoptions { "/MP" .. safeProcs, "/FC", "/we26409", "/we26400", "/we26401", "/bigobj", "/FS" }
        disablewarnings { "4251", "4275" }
    end
filter {}

filter { "system:windows", "action:vs*", "configurations:Debug", "kind:not StaticLib" }
    if customToolset == "ClangCL" then
        linkoptions { "/DEBUG:GHASH" }
    else
        linkoptions { "/DEBUG:FULL" }
    end
filter {}

filter { "action:gmake*" }
    buildoptions { "-pipe" }
filter {}

filter { "system:windows", "action:gmake*" }
    linkoptions { "-static-libgcc", "-static-libstdc++", "-Wl,-Bstatic,--whole-archive", "-lwinpthread", "-Wl,--no-whole-archive" }
filter {}

filter { "system:not windows" }
    pic "On"
filter {}

filter { "system:linux", "action:gmake*" }
    -- Prefer mold (ultra-fast multi-threaded linker), fallback gracefully if not installed
    local hasMold = (os.execute("command -v mold >/dev/null 2>&1") == 0)
    local hasLld = (os.execute("command -v ld.lld >/dev/null 2>&1") == 0)
    if hasMold then
        linkoptions { "-fuse-ld=mold" }
    elseif hasLld then
        linkoptions { "-fuse-ld=lld" }
    end
filter {}

filter { "system:macosx", "action:xcode*" }
    cppdialect "C++20"
    xcodebuildsettings {
        ["ONLY_ACTIVE_ARCH"] = "YES",
        ["CLANG_CXX_LANGUAGE_STANDARD"] = "c++20"
    }
filter {}

filter { "system:macosx", "action:xcode*", "configurations:Debug" }
    xcodebuildsettings {
        ["DEBUG_INFORMATION_FORMAT"] = "dwarf"
    }
filter {}

-- ========== Include Directories Map ==========

IncludeDir = {}
IncludeDir["Engine_Source"]       = wksRoot .. "/Engine/Source"
IncludeDir["Engine_Runtime"]      = wksRoot .. "/Engine/Source/Runtime"
IncludeDir["Engine_Framework"]    = wksRoot .. "/Engine/Source/Framework"

IncludeDir["Engine_Core"]         = wksRoot .. "/Engine/Source/Runtime/Core/Include"
IncludeDir["Engine_Math"]         = wksRoot .. "/Engine/Source/Runtime/Math/Include"
IncludeDir["Engine_RHI"]          = wksRoot .. "/Engine/Source/Runtime/RHI/Include"
IncludeDir["Engine_Renderer2D"]   = wksRoot .. "/Engine/Source/Runtime/Renderer2D/Include"
IncludeDir["Engine_Physics"]      = wksRoot .. "/Engine/Source/Runtime/Physics/Include"
IncludeDir["Engine_Scripting"]    = wksRoot .. "/Engine/Source/Runtime/Scripting/Include"
IncludeDir["Engine_Scene"]        = wksRoot .. "/Engine/Source/Runtime/Scene/Include"
IncludeDir["Engine_Testing"]      = wksRoot .. "/Engine/Source/Runtime/Testing/Include"
IncludeDir["Engine_UI"]           = wksRoot .. "/Engine/Source/Runtime/UI/Include"
IncludeDir["Engine_Window"]       = wksRoot .. "/Engine/Source/Runtime/Window/Include"
IncludeDir["Engine_Network"]      = wksRoot .. "/Engine/Source/Runtime/Network/Include"

IncludeDir["Engine_Asset"]        = wksRoot .. "/Engine/Source/Framework/Asset/Include"
IncludeDir["Engine_Input"]        = wksRoot .. "/Engine/Source/Framework/Input/Include"
IncludeDir["Engine_Gameplay"]     = wksRoot .. "/Engine/Source/Framework/Gameplay/Include"
IncludeDir["Engine_App"]          = wksRoot .. "/Engine/Source/Framework/Application/Include"
IncludeDir["Engine_VCS"]          = wksRoot .. "/Engine/Source/Framework/VCS/Include"


IncludeDir["ThirdParty_Logger"]   = wksRoot .. "/ThirdParty/Customizable_Logger/Include"
IncludeDir["ThirdParty_GLFW"]     = wksRoot .. "/ThirdParty/GLFW/glfw/include"
IncludeDir["ThirdParty_GLAD"]     = wksRoot .. "/ThirdParty/GLAD/include"
IncludeDir["ThirdParty_ImGui"]    = wksRoot .. "/ThirdParty/IMGUI/ImGui"
IncludeDir["ThirdParty_GLM"]      = wksRoot .. "/ThirdParty/GLM"
IncludeDir["ThirdParty_stb"]      = wksRoot .. "/ThirdParty/stb_image"
IncludeDir["ThirdParty_Velox"]    = wksRoot .. "/ThirdParty/Velox/include"
IncludeDir["ThirdParty_Vulkan"]   = wksRoot .. "/ThirdParty/Vulkan/include"
IncludeDir["ThirdParty_volk"]     = wksRoot .. "/ThirdParty/volk"
IncludeDir["ThirdParty_OpenGLES"] = wksRoot .. "/ThirdParty/OpenGL-Registry/api"
IncludeDir["ThirdParty_miniaudio"]= wksRoot .. "/ThirdParty/miniaudio"
IncludeDir["ThirdParty_ForgeUI"]  = wksRoot .. "/ThirdParty/ForgeUI/include"
IncludeDir["ThirdParty_md4c"]     = wksRoot .. "/ThirdParty/md4c/src"

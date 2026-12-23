-- ==============================================================================
-- TimeEngine Master Modular Premake5 Workspace
-- ==============================================================================

workspace "TimeEngine"
    location ("Artifacts/Intermediate/ProjectFiles/" .. (_ACTION or "vs2022"))
    cppdialect "C++20"
    filter "system:not macosx"
        architecture "x64"
    filter {}
    startproject "TimeEditor"

    configurations { "Debug", "Release", "Dist" }

-- Target specific graphics backend option (dx11, opengl, vulkan, opengles, metal, all)
newoption {
    trigger = "graphics-api",
    value = "API",
    description = "Target specific graphics backend (dx11, opengl, vulkan, opengles, metal, all)",
    allowed = {
        { "all", "Include all supported graphics backends (default)" },
        { "dx11", "DirectX 11 backend only (excludes OpenGL, Vulkan, OpenGLES, Metal)" },
        { "opengl", "Desktop OpenGL backend only (excludes DirectX 11, Vulkan, OpenGLES, Metal)" },
        { "vulkan", "Vulkan backend only (excludes DirectX 11, OpenGL, OpenGLES, Metal)" },
        { "opengles", "OpenGL ES backend only (excludes DirectX 11, OpenGL, Vulkan, Metal)" },
        { "metal", "Metal backend only (excludes DirectX 11, OpenGL, Vulkan, OpenGLES)" }
    },
    default = "all"
}

-- Target specific UI backend option (all, imgui, forgeui)
newoption {
    trigger = "ui-backend",
    value = "UI",
    description = "Target specific UI backend (all, imgui, forgeui)",
    allowed = {
        { "all", "Include both ImGui and ForgeUI backends (default)" },
        { "imgui", "ImGui backend only (excludes ForgeUI)" },
        { "forgeui", "ForgeUI backend only (excludes ImGui)" }
    },
    default = "all"
}

-- Load Common Setup (Toolsets, Flags, Output paths, Include Directories)
dofile "Scripts/Premake/Common.lua"

-- Load Codebase Rule Checker ('premake5 check-rules')
dofile "Scripts/Premake/Rules.lua"

-- Include Sub-Projects in Tiered Order
include "ThirdParty"
include "Tools/TEHT/Premake5.lua"
include "Engine"
include "Plugins"
include "TimeEditor"

-- ========== Root Workspace Projects (In-IDE Browsing) ==========
group "Workspace"

project "Docs"
    kind "None"
    language "C++"
    files {
        "Docs/**",
        "*.md",
        "*.txt",
        "LICENSE"
    }
    vpaths {
        ["*"] = { "Docs/**", "*.md", "*.txt", "LICENSE*" }
    }

project "Resources"
    kind "None"
    language "C++"
    files {
        "Resources/**"
    }
    vpaths {
        ["*"] = { "Resources/**" }
    }

project "Config"
    kind "None"
    language "C++"
    files {
        "Config/**",
        ".agentsrules",
        ".clang-format",
        ".gitattributes",
        ".gitignore",
        ".gitmodules"
    }
    vpaths {
        ["*"] = { "Config/**", ".*" }
    }

project "Scripts"
    kind "None"
    language "C++"
    files {
        "Scripts/**.bat",
        "Scripts/**.sh",
        "Scripts/**.py",
        "Scripts/**.lua"
    }
    vpaths {
        ["*"] = { "Scripts/**" }
    }

project "Premake"
    kind "None"
    language "C++"
    files {
        "Premake5.lua",
        "**/Premake5.lua",
        "Scripts/Premake/**.lua"
    }
    vpaths {
        ["*"] = { "*Premake5.lua", "Scripts/Premake/**" }
    }

project "Github"
    kind "None"
    language "C++"
    files {
        ".github/**"
    }
    vpaths {
        ["*"] = { ".github/**" }
    }

project "Agents"
    kind "None"
    language "C++"
    files {
        ".agents/**"
    }
    vpaths {
        ["*"] = { ".agents/**" }
    }

group ""

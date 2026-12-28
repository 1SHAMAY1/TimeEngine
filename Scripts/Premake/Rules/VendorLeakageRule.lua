-- =============================================================================
-- VendorLeakageRule.lua: Premake Code Quality Rule for Strict Vendor Isolation
-- =============================================================================

local M = {}

local vendorRules = {
    {
        name = "Velox Physics",
        id = "TE_VND01",
        headerPatterns = { "#%s*include%s*[<\"]velox/" },
        symbolPatterns = { "%f[%a]vx[A-Z]%w+", "%f[%a]Velox::" },
        allowedPaths = {
            "Engine/src/Core/Physics/", "Engine/Include/Core/Physics/",
            "Engine/Source/Runtime/Physics/", "Engine/Source/Runtime/Core/Include/Core/Physics/"
        },
        msg = "Velox physics header/symbol leaked outside Physics subsystem. Must use TimeEngine Physics abstractions."
    },
    {
        name = "GLFW",
        id = "TE_VND02",
        headerPatterns = { "#%s*include%s*[<\"]GLFW/", "#%s*include%s*[<\"]glfw3%.h" },
        symbolPatterns = { "%f[%a]glfw[A-Z]%w+" },
        allowedPaths = {
            "Engine/src/Window/", "Engine/Include/Window/",
            "Engine/src/Platform/Windows/", "Engine/src/Platform/Linux/", "Engine/src/Platform/Mac/",
            "Engine/src/Utils/Platform/", "Engine/src/Utils/TimeGUI", "Engine/src/Core/Input/Input.cpp",
            "Engine/src/UI/",
            "Engine/Source/Runtime/Window/", "Engine/Source/Runtime/UI/",
            "Engine/Source/Framework/Input/",
            "Engine/Source/Runtime/RHI/Source/Backends/Vulkan/"
        },
        msg = "GLFW header/symbol leaked outside Window/Platform backend. Must use TimeEngine Window & Input abstractions."
    },
    {
        name = "OpenGL (GLAD / Desktop GL)",
        id = "TE_VND03",
        headerPatterns = { "#%s*include%s*[<\"]glad/glad.*%.h", "#%s*include%s*[<\"]GL/gl" },
        symbolPatterns = { "%f[%a]glad_%w+", "%f[%a]gl[A-Z]%w+" },
        allowedPaths = {
            "Engine/src/Renderer/OpenGL/", "Engine/Include/Renderer/OpenGL/",
            "Engine/src/Renderer/OpenGLES/", "Engine/Include/Renderer/OpenGLES/",
            "Engine/src/Renderer/ShaderLibrary.cpp",
            "Engine/Source/Runtime/RHI/Source/Backends/OpenGL/",
            "Engine/Source/Runtime/RHI/Source/Backends/OpenGLES/",
            "Engine/Source/Runtime/RHI/Include/Renderer/OpenGL/",
            "Engine/Source/Runtime/RHI/Include/Renderer/OpenGLES/",
            "Engine/Source/Runtime/RHI/Source/ShaderLibrary.cpp",
            "Engine/Source/Runtime/UI/Source/ForgeUI/ForgeUIOpenGLBackend.cpp"
        },
        msg = "OpenGL/GLAD header/symbol leaked outside OpenGL/OpenGLES renderer backend. Must use TimeEngine Renderer2D/RenderCommand abstractions."
    },
    {
        name = "OpenGL ES",
        id = "TE_VND04",
        headerPatterns = { "#%s*include%s*[<\"]GLES", "#%s*include%s*[<\"]glad/glad_gles" },
        symbolPatterns = { "%f[%a]gl[A-Z]%w+" },
        allowedPaths = {
            "Engine/src/Renderer/OpenGLES/", "Engine/Include/Renderer/OpenGLES/",
            "Engine/src/Renderer/OpenGL/", "Engine/Include/Renderer/OpenGL/",
            "Engine/src/Renderer/ShaderLibrary.cpp",
            "Engine/Source/Runtime/RHI/Source/Backends/OpenGLES/",
            "Engine/Source/Runtime/RHI/Source/Backends/OpenGL/",
            "Engine/Source/Runtime/RHI/Include/Renderer/OpenGLES/",
            "Engine/Source/Runtime/RHI/Include/Renderer/OpenGL/",
            "Engine/Source/Runtime/RHI/Source/ShaderLibrary.cpp",
            "Engine/Source/Runtime/UI/Source/ForgeUI/ForgeUIOpenGLESBackend.cpp"
        },
        msg = "OpenGL ES header/symbol leaked outside OpenGLES renderer backend. Must use TimeEngine Renderer abstractions."
    },
    {
        name = "Vulkan / Volk",
        id = "TE_VND05",
        headerPatterns = { "#%s*include%s*[<\"]vulkan/", "#%s*include%s*[<\"]volk%.h" },
        symbolPatterns = { "%f[%a]Vk[A-Z]%w+", "%f[%a]vk[A-Z]%w+" },
        allowedPaths = {
            "Engine/src/Renderer/Vulkan/", "Engine/Include/Renderer/Vulkan/",
            "Engine/Source/Runtime/RHI/Source/Backends/Vulkan/",
            "Engine/Source/Runtime/RHI/Include/Renderer/Vulkan/",
            "Engine/Source/Runtime/UI/Source/ForgeUI/ForgeUIVulkanBackend.cpp"
        },
        msg = "Vulkan/Volk header/symbol leaked outside Vulkan renderer backend. Must use TimeEngine Renderer abstractions."
    },
    {
        name = "DirectX 11",
        id = "TE_VND06",
        headerPatterns = { "#%s*include%s*[<\"]d3d11%.h", "#%s*include%s*[<\"]dxgi%.h", "#%s*include%s*[<\"]d3dcompiler%.h", "#%s*include%s*[<\"]directx/" },
        symbolPatterns = { "%f[%a]ID3D11%w+", "%f[%a]IDXGI%w+", "%f[%a]D3D11_%w+" },
        allowedPaths = {
            "Engine/src/Renderer/DirectX11/", "Engine/Include/Renderer/DirectX11/",
            "Engine/src/Window/WindowsWindow.cpp",
            "Engine/src/Platform/Windows/",
            "Engine/Source/Runtime/RHI/Source/Backends/DirectX11/",
            "Engine/Source/Runtime/RHI/Include/Renderer/DirectX11/",
            "Engine/Source/Runtime/Window/Source/WindowsWindow.cpp",
            "Engine/Source/Runtime/UI/Source/ForgeUI/ForgeUIDX11Backend.cpp"
        },
        msg = "DirectX 11 header/symbol leaked outside DirectX11 renderer backend. Must use TimeEngine Renderer abstractions."
    },
    {
        name = "Metal",
        id = "TE_VND07",
        headerPatterns = { "#%s*include%s*[<\"]Metal/Metal%.h", "#%s*include%s*[<\"]metal/" },
        symbolPatterns = { "%f[%a]MTL%w+" },
        allowedPaths = {
            "Engine/src/Renderer/Metal/", "Engine/Include/Renderer/Metal/",
            "Engine/Source/Runtime/RHI/Source/Backends/Metal/",
            "Engine/Source/Runtime/RHI/Include/Renderer/Metal/",
            "Engine/Source/Runtime/UI/Source/ForgeUI/ForgeUIMetalBackend"
        },
        msg = "Metal header/symbol leaked outside Metal renderer backend. Must use TimeEngine Renderer abstractions."
    },
    {
        name = "ImGui",
        id = "TE_VND08",
        headerPatterns = { "#%s*include%s*[<\"]imgui", "#%s*include%s*[<\"]backends/imgui", "#%s*include%s*[<\"]imconfig%.h" },
        symbolPatterns = {
            "%f[%a]ImGui%w*",
            "%f[%a]IM_[A-Z0-9_]+",
            "%f[%a]ImVec[24]%f[%A]",
            "%f[%a]ImDrawList%f[%A]",
            "%f[%a]ImDrawData%f[%A]",
            "%f[%a]ImDrawFlags%w*",
            "%f[%a]ImFont%w*",
            "%f[%a]ImColor%f[%A]",
            "%f[%a]ImRect%f[%A]",
            "%f[%a]ImTextureID%f[%A]",
            "%f[%a]Im[US]%d+%f[%A]"
        },
        allowedPaths = {
            "Engine/src/UI/ImGui", "Engine/src/UI/ImGuiBackend.cpp",
            "Engine/Source/Runtime/UI/Source/ImGui", "Engine/Source/Runtime/UI/Source/UI/ImGui",
            "Engine/Source/Runtime/UI/Source/UIAPI.cpp", "Engine/Source/Runtime/UI/Include/UIBackendType.hpp",
            "Engine/Source/Runtime/UI/Include/UIAPI.hpp"
        },
        msg = "ImGui header/symbol leaked outside UI subsystem backend (Engine/Source/Runtime/UI/Source/ImGui/). TimeGUI and client code must NOT reference ImGui directly."
    },
    {
        name = "ForgeUI",
        id = "TE_VND11",
        headerPatterns = { "#%s*include%s*[<\"]ForgeUI", "#%s*include%s*[<\"]ForgeUI/" },
        symbolPatterns = { "%f[%a]forge::", "%f[%a]ForgeContext%f[%A]", "%f[%a]ForgeDrawList%f[%A]" },
        allowedPaths = {
            "Engine/src/UI/ForgeUI", "Engine/src/UI/ForgeUIBackend.cpp",
            "Engine/Source/Runtime/UI/Source/ForgeUI", "Engine/Source/Runtime/UI/Source/UI/ForgeUI",
            "Engine/Source/Runtime/UI/Source/UIEngine.cpp", "Engine/Source/Runtime/UI/Source/TimeGUI.cpp",
            "Engine/Source/Runtime/UI/Source/UIAPI.cpp", "Engine/Source/Runtime/UI/Include/UIBackendType.hpp",
            "Engine/Source/Runtime/UI/Include/UIAPI.hpp"
        },
        msg = "ForgeUI header/symbol leaked outside UI subsystem backend (Engine/Source/Runtime/UI/Source/ForgeUI/). TimeGUI and client code must NOT reference ForgeUI directly."
    },
    {
        name = "STB Libraries (stb_image, stb_truetype, stb_image_write, stb_rect_pack)",
        id = "TE_VND09",
        headerPatterns = {
            "#%s*include%s*[<\"]stb_image%.h",
            "#%s*include%s*[<\"]stb_truetype%.h",
            "#%s*include%s*[<\"]stb_image_write%.h",
            "#%s*include%s*[<\"]stb_rect_pack%.h",
            "#%s*include%s*[<\"]stb/"
        },
        symbolPatterns = { "%f[%a]stbi_%w+", "%f[%a]stbtt_%w+", "%f[%a]stbiw_%w+", "%f[%a]stbrp_%w+" },
        allowedPaths = {
            "Engine/src/Core/Asset/AssetManager.cpp",
            "Engine/src/Renderer/Texture.cpp",
            "Engine/Source/Framework/Asset/Source/AssetManager.cpp",
            "Engine/Source/Runtime/RHI/Source/Texture.cpp"
        },
        msg = "STB library header/symbol leaked directly. Must use TimeEngine AssetManager / Texture abstractions."
    },
    {
        name = "Customizable_Logger",
        id = "TE_VND10",
        headerPatterns = { "#%s*include%s*[<\"]Customizable_Logger" },
        symbolPatterns = { "%f[%a]Customizable_Logger::" },
        allowedPaths = {
            "Engine/src/Utils/Logger", "Engine/Include/Utils/Logger", "Engine/src/Core/Log.cpp",
            "Engine/Source/Runtime/Core/Source/Log.cpp", "Engine/Source/Runtime/Core/Include/Log.h",
            "Engine/Source/Runtime/Core/Include/Core/Log.h"
        },
        msg = "Customizable_Logger header/symbol leaked directly. Must use TimeEngine Logger and TE_LOG_* macros."
    },
    {
        name = "GLM",
        id = "TE_VND12",
        headerPatterns = { "#%s*include%s*[<\"]glm/" },
        symbolPatterns = { "%f[%a]glm::", "%f[%a]glm::vec2%f[%A]", "%f[%a]glm::vec3%f[%A]", "%f[%a]glm::vec4%f[%A]", "%f[%a]glm::mat4%f[%A]", "%f[%a]glm::quat%f[%A]" },
        allowedPaths = {
            "Engine/src/Utils/Math/GLM/",
            "Engine/Source/Runtime/Math/"
        },
        msg = "GLM header/symbol leaked outside Math Subsystem GLM backend. Must use TimeEngine Math abstractions (TEMatrix4, TEVector, TEQuat, etc.)."
    },
    {
        name = "TimeGUI Anti-Cycle Rule",
        id = "TE_VND13",
        headerPatterns = { "#%s*include%s*[<\"][^>\"]*TimeGUI" },
        symbolPatterns = { "%f[%a]TimeGUI::" },
        forbiddenPaths = {
            "Engine/src/UI/ImGui", "Engine/src/UI/ForgeUI",
            "Engine/Source/Runtime/UI/Source/ImGui", "Engine/Source/Runtime/UI/Source/ForgeUI"
        },
        msg = "Cyclic dependency violation: TimeGUI facade cannot be called or included inside UI backend implementations (ImGui, ForgeUI, or Metal/OpenGL/DX11 UI backend glue). Architecture flow is TimeGUI -> UIEngine/UIAPI -> Backend (ImGui/ForgeUI)."
    }
}

local function isPathAllowed(normPath, allowedList)
    if not allowedList then return true end
    for _, allowed in ipairs(allowedList) do
        if normPath:find(allowed, 1, true) then
            return true
        end
    end
    return false
end

local function isPathForbidden(normPath, forbiddenList)
    if not forbiddenList then return false end
    for _, forbidden in ipairs(forbiddenList) do
        if normPath:find(forbidden, 1, true) then
            return true
        end
    end
    return false
end

function M.CheckFile(filepath)
    local violations = {}
    local normPath = filepath:gsub("\\", "/")

    if normPath:find("/Vendor/") or normPath:match("^Vendor/") then
        return violations
    end

    local f = io.open(filepath, "r")
    if not f then return violations end

    local lineNum = 0
    local inBlockComment = false

    for line in f:lines() do
        lineNum = lineNum + 1
        local trimmed = line:match("^%s*(.-)%s*$")

        -- Block comment tracking
        if inBlockComment then
            if trimmed:find("%*/") then
                inBlockComment = false
                trimmed = trimmed:gsub(".-%*/", "")
            else
                trimmed = ""
            end
        end

        if trimmed:find("/%*") then
            if trimmed:find("%*/") then
                trimmed = trimmed:gsub("/%*.-%*/", "")
            else
                inBlockComment = true
                trimmed = trimmed:gsub("/%*.*", "")
            end
        end

        local code = trimmed:gsub("//.*", "")

        if #code > 0 and not code:find("ALLOW_VENDOR_CALL") and not code:find("NOLINT") then
            local codeNoStrings = code:gsub('"(.-)"', '""')
            for _, rule in ipairs(vendorRules) do
                local matched = false
                local matchedPattern = ""

                -- 1. Check header includes
                if rule.headerPatterns then
                    for _, pat in ipairs(rule.headerPatterns) do
                        if code:find(pat) then
                            matched = true
                            matchedPattern = pat
                            break
                        end
                    end
                end

                -- 2. Check symbol/type usages (with string literals stripped)
                if not matched and rule.symbolPatterns then
                    for _, pat in ipairs(rule.symbolPatterns) do
                        if codeNoStrings:find(pat) then
                            matched = true
                            matchedPattern = pat
                            break
                        end
                    end
                end

                if matched then
                    local isViolation = false
                    if rule.allowedPaths and not isPathAllowed(normPath, rule.allowedPaths) then
                        isViolation = true
                    elseif rule.forbiddenPaths and isPathForbidden(normPath, rule.forbiddenPaths) then
                        isViolation = true
                    end

                    if isViolation then
                        table.insert(violations, {
                            file = filepath,
                            line = lineNum,
                            code = rule.id,
                            message = rule.msg,
                            snippet = trimmed
                        })
                    end
                end
            end
        end
    end
    f:close()
    return violations
end

return M

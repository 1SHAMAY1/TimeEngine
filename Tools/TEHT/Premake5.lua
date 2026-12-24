-- ========== TEHT (TimeEngine Header Tool) ==========
-- Lightweight modular incremental reflection header scanner.

group "Tools"
project "TEHT"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    staticruntime "off"

    targetdir (wksRoot .. "/Artifacts/Bin/" .. outputdir .. "/%{prj.name}")
    objdir (wksRoot .. "/Artifacts/Intermediate/" .. outputdir .. "/%{prj.name}")

    files {
        "**.hpp",
        "**.cpp"
    }

    filter "configurations:Debug"
        symbols "On"
    filter "configurations:Release or Dist"
        optimize "On"
    filter "system:windows"
        systemversion "latest"
    filter {}

group ""

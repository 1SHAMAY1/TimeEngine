-- =============================================================================
-- Rules.lua: Master Code Quality, Architecture & Safety Rules for TimeEngine
-- Loads modular code-level rules from Scripts/Premake/Rules/
-- =============================================================================

local rulesDir = _SCRIPT_DIR or "Scripts/Premake"
local rootDir = _MAIN_SCRIPT_DIR or path.getabsolute(rulesDir .. "/../..")

local MemorySafetyRule     = dofile(rulesDir .. "/Rules/EngineTypesAndMemorySafetyRule.lua")
local AISlopRule           = dofile(rulesDir .. "/Rules/AISlopRule.lua")
local CopyrightDetectorRule = dofile(rulesDir .. "/Rules/CopyrightDetectorRule.lua")
local VendorLeakageRule    = dofile(rulesDir .. "/Rules/VendorLeakageRule.lua")

local function getSourceFiles()
    local sourcePatterns = {
        rootDir .. "/Engine/Source/Runtime/**.h",
        rootDir .. "/Engine/Source/Runtime/**.hpp",
        rootDir .. "/Engine/Source/Runtime/**.cpp",
        rootDir .. "/Engine/Source/Runtime/**.inl",
        rootDir .. "/Engine/Source/Framework/**.h",
        rootDir .. "/Engine/Source/Framework/**.hpp",
        rootDir .. "/Engine/Source/Framework/**.cpp",
        rootDir .. "/Engine/Source/Framework/**.inl",
        rootDir .. "/TimeEditor/Source/**.h",
        rootDir .. "/TimeEditor/Source/**.hpp",
        rootDir .. "/TimeEditor/Source/**.cpp",
        rootDir .. "/Plugins/Shipping/**.h",
        rootDir .. "/Plugins/Shipping/**.hpp",
        rootDir .. "/Plugins/Shipping/**.cpp",
        rootDir .. "/Plugins/Experimental/**.h",
        rootDir .. "/Plugins/Experimental/**.hpp",
        rootDir .. "/Plugins/Experimental/**.cpp"
    }

    local allFiles = {}
    for _, pattern in ipairs(sourcePatterns) do
        local matches = os.matchfiles(pattern)
        for _, f in ipairs(matches) do
            local norm = path.normalize(f)
            if not norm:find("/ThirdParty/") and not norm:match("^ThirdParty/") and
               not norm:find("/Vendor/") and not norm:match("^Vendor/") and
               not norm:find("/Testing/Fixtures/") and not norm:find("/Tests/") and
               not norm:find("/CLI/") and not norm:find("/Tools/") then
                allFiles[norm] = true
            end
        end
    end
    return allFiles
end

local function printViolations(list)
    for _, v in ipairs(list) do
        local loc = v.file
        if v.line and v.line > 0 then
            loc = string.format("%s(%d)", v.file, v.line)
        end
        print(string.format("%s: error %s: %s", loc, v.code, v.message))
        if v.snippet and #v.snippet > 0 then
            print(string.format("    -> %s", v.snippet))
        end
    end
end

newaction {
    trigger     = "check-memory-safety",
    description = "Checks TimeEngine smart pointer, container, string, and raw memory allocations",
    execute     = function ()
        print(">>> Running TimeEngine Types & Memory Safety Rule Check...")
        local files = getSourceFiles()
        local total = {}
        for f, _ in pairs(files) do
            local res = MemorySafetyRule.CheckFile(f)
            for _, v in ipairs(res) do table.insert(total, v) end
        end
        printViolations(total)
        print(string.format("Memory & Types Safety Violations: %d", #total))
        if #total > 0 then os.exit(1) end
    end
}

newaction {
    trigger     = "check-ai-slop",
    description = "Checks for AI boilerplate, LLM markers, and placeholder comments",
    execute     = function ()
        print(">>> Running TimeEngine AI Slop & Boilerplate Rule Check...")
        local files = getSourceFiles()
        local total = {}
        for f, _ in pairs(files) do
            local res = AISlopRule.CheckFile(f)
            for _, v in ipairs(res) do table.insert(total, v) end
        end
        printViolations(total)
        print(string.format("AI Slop Violations: %d", #total))
        if #total > 0 then os.exit(1) end
    end
}

newaction {
    trigger     = "check-copyright",
    description = "Checks for competitor references and copyright violations",
    execute     = function ()
        print(">>> Running TimeEngine Competitor & Copyright Rule Check...")
        local files = getSourceFiles()
        local total = {}
        for f, _ in pairs(files) do
            local res = CopyrightDetectorRule.CheckFile(f)
            for _, v in ipairs(res) do table.insert(total, v) end
        end
        printViolations(total)
        print(string.format("Copyright Violations: %d", #total))
        if #total > 0 then os.exit(1) end
    end
}

newaction {
    trigger     = "check-vendor-leakage",
    description = "Checks for direct ThirdParty/Vendor headers leaking into public engine API",
    execute     = function ()
        print(">>> Running TimeEngine Strict ThirdParty Isolation Rule Check...")
        local files = getSourceFiles()
        local total = {}
        for f, _ in pairs(files) do
            local res = VendorLeakageRule.CheckFile(f)
            for _, v in ipairs(res) do table.insert(total, v) end
        end
        printViolations(total)
        print(string.format("ThirdParty Isolation Violations: %d", #total))
        if #total > 0 then os.exit(1) end
    end
}

newaction {
    trigger     = "check-rules-tests",
    description = "Runs automated verification tests for all Rule Checker rules against test fixtures",
    execute     = function ()
        print("=================================================================")
        print("  TimeEngine Rule Checker Self-Test Suite")
        print("=================================================================")

        -- 1. Test PASS fixtures (Must produce 0 violations)
        local passPatterns = {
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Pass/**.h",
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Pass/**.hpp",
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Pass/**.cpp"
        }
        local passFiles = {}
        for _, pat in ipairs(passPatterns) do
            for _, f in ipairs(os.matchfiles(pat)) do
                passFiles[path.normalize(f)] = true
            end
        end

        local passViolations = {}
        for f, _ in pairs(passFiles) do
            for _, v in ipairs(MemorySafetyRule.CheckFile(f)) do table.insert(passViolations, v) end
            for _, v in ipairs(VendorLeakageRule.CheckFile(f)) do table.insert(passViolations, v) end
            for _, v in ipairs(AISlopRule.CheckFile(f)) do table.insert(passViolations, v) end
            for _, v in ipairs(CopyrightDetectorRule.CheckFile(f)) do table.insert(passViolations, v) end
        end

        if #passViolations > 0 then
            print("FAILED: Compliant pass fixtures produced unexpected violations:")
            printViolations(passViolations)
            os.exit(1)
        else
            print("  [PASS] Compliant test fixtures verified cleanly (0 violations).")
        end

        -- 2. Test FAIL fixtures (Must catch intentional violations across all rules)
        local failPatterns = {
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Fail/**.h",
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Fail/**.hpp",
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Fail/**.cpp",
            rootDir .. "/Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Fail/**.bak*"
        }
        local failFiles = {}
        for _, pat in ipairs(failPatterns) do
            for _, f in ipairs(os.matchfiles(pat)) do
                failFiles[path.normalize(f)] = true
            end
        end

        local failViolations = {}
        for f, _ in pairs(failFiles) do
            for _, v in ipairs(MemorySafetyRule.CheckFile(f)) do table.insert(failViolations, v) end
            for _, v in ipairs(VendorLeakageRule.CheckFile(f)) do table.insert(failViolations, v) end
            for _, v in ipairs(AISlopRule.CheckFile(f)) do table.insert(failViolations, v) end
            for _, v in ipairs(CopyrightDetectorRule.CheckFile(f)) do table.insert(failViolations, v) end
        end

        if #failViolations == 0 then
            print("FAILED: Violating test fixtures were not caught by rule checker!")
            os.exit(1)
        else
            print(string.format("  Detected %d total violations across all rule checkers in failing test fixtures:", #failViolations))
            printViolations(failViolations)
            print("-----------------------------------------------------------------")
            print(string.format("  [PASS] Successfully caught all %d violations across all rules.", #failViolations))
        end

        print("=================================================================")
        print("  Rule Checker Self-Test: ALL TESTS PASSED")
        print("=================================================================")
    end
}

newaction {
    trigger     = "check-rules",
    description = "Runs all TimeEngine code quality, architectural isolation, type safety, and memory rules",
    execute     = function ()
        print("=================================================================")
        print("  TimeEngine Code Quality & Architecture Safety Check")
        print("=================================================================")

        local files = getSourceFiles()
        local totalViolations = {}
        local scannedCount = 0

        for f, _ in pairs(files) do
            scannedCount = scannedCount + 1

            -- 1. TimeEngine Types & Memory Safety
            for _, v in ipairs(MemorySafetyRule.CheckFile(f)) do table.insert(totalViolations, v) end

            -- 2. AI Slop & Boilerplate
            for _, v in ipairs(AISlopRule.CheckFile(f)) do table.insert(totalViolations, v) end

            -- 3. Copyright & Competitors
            for _, v in ipairs(CopyrightDetectorRule.CheckFile(f)) do table.insert(totalViolations, v) end

            -- 4. Strict ThirdParty Isolation
            for _, v in ipairs(VendorLeakageRule.CheckFile(f)) do table.insert(totalViolations, v) end
        end

        printViolations(totalViolations)

        print("-----------------------------------------------------------------")
        print(string.format("  Files Scanned: %d", scannedCount))
        print(string.format("  Total Rule Violations: %d", #totalViolations))
        print("=================================================================")

        if #totalViolations > 0 then
            os.exit(1)
        end
    end
}

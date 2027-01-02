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

newoption {
    trigger     = "changed-only",
    description = "Only scan newly edited, added, or untracked source files (via git)"
}

local function getAllSourceFiles()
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

local function collectGitPaths(output, targetSet, gitRoot)
    if not output or #output == 0 then
        return
    end
    for line in output:gmatch("[^\r\n]+") do
        local trimmed = line:gsub("^%s*(.-)%s*$", "%1")
        if #trimmed >= 2 and trimmed:sub(1, 1) == '"' and trimmed:sub(-1) == '"' then
            trimmed = trimmed:sub(2, -2)
        end
        if #trimmed > 0 then
            local fullPath = path.normalize(gitRoot .. "/" .. trimmed)
            targetSet[fullPath] = true
        end
    end
end

local function getGitChangedFiles()
    local nullRedirect = os.ishost("windows") and " 2>NUL" or " 2>/dev/null"

    local topLevel, topCode = os.outputof(string.format('git -C "%s" rev-parse --show-toplevel%s', rootDir, nullRedirect))
    if topCode ~= 0 or not topLevel then
        return nil
    end
    topLevel = topLevel:gsub("^%s*(.-)%s*$", "%1")
    if #topLevel == 0 then
        return nil
    end
    topLevel = path.normalize(topLevel)

    local changed = {}

    local _, headCode = os.outputof(string.format('git -C "%s" rev-parse --verify HEAD%s', topLevel, nullRedirect))
    if headCode == 0 then
        local diffOut, diffCode = os.outputof(string.format('git -C "%s" -c core.quotepath=false diff --name-only --diff-filter=ACMRTUXB HEAD%s', topLevel, nullRedirect))
        if diffCode ~= 0 then
            return nil
        end
        collectGitPaths(diffOut, changed, topLevel)

        local cachedOut, cachedCode = os.outputof(string.format('git -C "%s" -c core.quotepath=false diff --cached --name-only --diff-filter=ACMRTUXB HEAD%s', topLevel, nullRedirect))
        if cachedCode ~= 0 then
            return nil
        end
        collectGitPaths(cachedOut, changed, topLevel)
    else
        local cachedOut, cachedCode = os.outputof(string.format('git -C "%s" -c core.quotepath=false diff --cached --name-only --diff-filter=ACMRTUXB%s', topLevel, nullRedirect))
        if cachedCode ~= 0 then
            return nil
        end
        collectGitPaths(cachedOut, changed, topLevel)

        local diffOut, diffCode = os.outputof(string.format('git -C "%s" -c core.quotepath=false diff --name-only --diff-filter=ACMRTUXB%s', topLevel, nullRedirect))
        if diffCode ~= 0 then
            return nil
        end
        collectGitPaths(diffOut, changed, topLevel)
    end

    local untrackedOut, untrackedCode = os.outputof(string.format('git -C "%s" -c core.quotepath=false ls-files --others --exclude-standard%s', topLevel, nullRedirect))
    if untrackedCode ~= 0 then
        return nil
    end
    collectGitPaths(untrackedOut, changed, topLevel)

    return changed
end

local function getSourceFiles()
    local allFiles = getAllSourceFiles()
    if not _OPTIONS["changed-only"] then
        return allFiles
    end

    local changedSet = getGitChangedFiles()
    if not changedSet then
        print("  [Note] --changed-only: git unavailable or not in a git repository; falling back to scanning all source files.")
        return allFiles
    end

    local isWindows = os.ishost("windows")
    local lowerMap = nil
    if isWindows then
        lowerMap = {}
        for f, _ in pairs(allFiles) do
            lowerMap[f:lower()] = f
        end
    end

    local filtered = {}
    for changedPath, _ in pairs(changedSet) do
        if allFiles[changedPath] then
            filtered[changedPath] = true
        elseif isWindows and lowerMap[changedPath:lower()] then
            filtered[lowerMap[changedPath:lower()]] = true
        end
    end

    return filtered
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

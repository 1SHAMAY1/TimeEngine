#include "AssetValidator.hpp"
#include "AssetManager.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"

static void AddIssue(AssetValidationResult &result, EAssetIssueSeverity severity, const TEString &code,
                     const TEString &message)
{
    AssetValidationIssue issue;
    issue.Severity = severity;
    issue.Code = code;
    issue.Message = message;
    result.Issues.push_back(issue);
    if (severity == EAssetIssueSeverity::Error)
        result.Passed = false;
}

TEString AssetValidator::GetFileExtensionLower(const TEString &filePath)
{
    int dotPos = filePath.FindLast(".");
    if (dotPos < 0)
        return "";
    return filePath.substr(static_cast<size_t>(dotPos)).ToLower();
}

TEString AssetValidator::GetParentDirectory(const TEString &filePath)
{
    int lastSlash = filePath.FindLast("/");
    int lastBackslash = filePath.FindLast("\\");
    int sepPos = lastSlash > lastBackslash ? lastSlash : lastBackslash;
    if (sepPos < 0)
        return ".";
    return filePath.substr(0, static_cast<size_t>(sepPos));
}

bool AssetValidator::IsAssetExtension(const TEString &ext)
{
    if (ext.empty())
        return false;
    return ext.Equals(".teasset", ESearchCase::IgnoreCase) || ext.Equals(".teproj", ESearchCase::IgnoreCase) ||
           ext.Equals(".teplugin", ESearchCase::IgnoreCase);
}

TEString AssetValidator::EscapeJson(const TEString &input)
{
    TEString out;
    out.reserve(input.size() + 8);
    for (size_t i = 0; i < input.size(); ++i)
    {
        char c = input[i];
        switch (c)
        {
        case '\"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
            break;
        }
    }
    return out;
}

void AssetValidator::CheckReferencedPaths(const TEString &content, const TEString &assetDir, const TEString &engineRoot,
                                          AssetValidationResult &result)
{
    static const char *s_RefKeys[] = {
        "ImagePath:", "TexturePath:", "FontPath:", "ScriptPath:", "AssetPath:", "SourcePath:", "TileSetPath:"};

    TEArray<TEString> lines = content.Split('\n');
    for (size_t i = 0; i < lines.size(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.empty() || line.StartsWith("#") || line.StartsWith("//"))
            continue;

        for (size_t k = 0; k < sizeof(s_RefKeys) / sizeof(s_RefKeys[0]); ++k)
        {
            TEString key = s_RefKeys[k];
            if (line.StartsWith(key))
            {
                TEString refPath = line.Mid(key.size()).Trim();
                // Strip optional surrounding quotes
                if (refPath.size() >= 2 && ((refPath[0] == '"' && refPath[refPath.size() - 1] == '"') ||
                                            (refPath[0] == '\'' && refPath[refPath.size() - 1] == '\'')))
                {
                    refPath = refPath.substr(1, refPath.size() - 2);
                }

                if (refPath.empty() || refPath == "none" || refPath == "null")
                    continue;

                bool found = false;
                if (TEFileSystem::Exists(refPath))
                    found = true;
                else if (!assetDir.empty() && TEFileSystem::Exists(assetDir / refPath))
                    found = true;
                else if (!engineRoot.empty() && TEFileSystem::Exists(engineRoot / refPath))
                    found = true;

                if (!found)
                {
                    AddIssue(result, EAssetIssueSeverity::Error, "BROKEN_REFERENCE",
                             "Referenced file not found for " + key + " " + refPath);
                }
            }
        }
    }
}

AssetValidationResult AssetValidator::ValidateFile(const TEString &filePath, const TEString &engineRoot)
{
    AssetValidationResult result;
    result.FilePath = filePath;
    result.Passed = true;

    if (!TEFileSystem::Exists(filePath))
    {
        AddIssue(result, EAssetIssueSeverity::Error, "FILE_NOT_FOUND", "Asset file does not exist.");
        return result;
    }

    if (TEFileSystem::IsDirectory(filePath))
    {
        AddIssue(result, EAssetIssueSeverity::Error, "IS_DIRECTORY", "Expected a file path, got a directory.");
        return result;
    }

    uint64_t size = TEFileSystem::FileSize(filePath);
    if (size == 0)
    {
        AddIssue(result, EAssetIssueSeverity::Error, "EMPTY_FILE", "Asset file is empty (0 bytes).");
        return result;
    }

    TEString ext = GetFileExtensionLower(filePath);
    TEString content = TEFileSystem::ReadAllText(filePath);
    if (content.empty())
    {
        AddIssue(result, EAssetIssueSeverity::Error, "READ_FAILED", "Failed to read asset file content.");
        return result;
    }

    if (ext.Equals(".teasset", ESearchCase::IgnoreCase) &&
        AssetManager::ParseTeAssetLine1Type(filePath).Equals("TScript", ESearchCase::IgnoreCase))
    {
        result.AssetType = "TScript";
        TScriptDiagnostic diag;
        if (!TScriptParser::ValidateSource(content, &diag))
        {
            AddIssue(result, EAssetIssueSeverity::Error, "TSCRIPT_PARSE_ERROR",
                     "Line " + TEString::FromInt(diag.line) + ": " + diag.message);
        }
        return result;
    }

    // Pure-ECS AssetTypeRegistry deserialization
    TEString line1Type =
        ext.Equals(".teasset", ESearchCase::IgnoreCase) ? AssetManager::ParseTeAssetLine1Type(filePath) : TEString();
    const AssetTypeDescriptor *desc = !line1Type.IsEmpty() ? AssetTypeRegistry::Get().FindByName(line1Type) : nullptr;
    if (!desc && !ext.IsEmpty())
        desc = AssetTypeRegistry::Get().FindByImportExtension(ext);
    if (desc && desc->LoadFn)
    {
        result.AssetType = desc->TypeName;
        AssetWorld tempWorld;
        constexpr AssetHandle tempHandle = 1;
        tempWorld.CreateAssetEntity(tempHandle, desc->TypeID, desc->TypeName, filePath.GetStem(), filePath);
        if (!desc->LoadFn(tempWorld, tempHandle, filePath))
        {
            AddIssue(result, EAssetIssueSeverity::Error, "DESERIALIZE_FAILED",
                     "Asset failed LoadFn() for type '" + result.AssetType + "'.");
        }
        tempWorld.DestroyAssetEntity(tempHandle);
    }
    else
    {
        result.AssetType = !line1Type.IsEmpty() ? line1Type : (ext.empty() ? "Unknown" : ext);
        AddIssue(result, EAssetIssueSeverity::Warning, "UNREGISTERED_TYPE",
                 "No asset type registered for '" + result.AssetType + "'. Performed basic checks only.");
    }

    TEString assetDir = GetParentDirectory(filePath);
    CheckReferencedPaths(content, assetDir, engineRoot, result);

    return result;
}

AssetValidationSummary AssetValidator::ValidatePath(const TEString &targetPath, const TEString &engineRoot)
{
    AssetValidationSummary summary;

    if (!TEFileSystem::Exists(targetPath))
    {
        AssetValidationResult missing;
        missing.FilePath = targetPath;
        missing.Passed = false;
        AddIssue(missing, EAssetIssueSeverity::Error, "PATH_NOT_FOUND", "Target path does not exist.");
        summary.Results.push_back(missing);
        summary.TotalChecked = 1;
        summary.FailedCount = 1;
        return summary;
    }

    if (TEFileSystem::IsDirectory(targetPath))
    {
        TEArray<TEString> files = TEFileSystem::GetFiles(targetPath, "", true);
        for (size_t i = 0; i < files.size(); ++i)
        {
            TEString ext = GetFileExtensionLower(files[i]);
            if (!IsAssetExtension(ext))
                continue;

            AssetValidationResult res = ValidateFile(files[i], engineRoot);
            summary.Results.push_back(res);
            summary.TotalChecked++;
            if (res.Passed)
                summary.PassedCount++;
            else
                summary.FailedCount++;
        }
    }
    else
    {
        AssetValidationResult res = ValidateFile(targetPath, engineRoot);
        summary.Results.push_back(res);
        summary.TotalChecked = 1;
        if (res.Passed)
            summary.PassedCount = 1;
        else
            summary.FailedCount = 1;
    }

    return summary;
}

TEString AssetValidator::FormatReportText(const AssetValidationSummary &summary)
{
    TEString out;
    out += "Asset Validation Summary: " + TEString::FromInt(static_cast<int>(summary.PassedCount)) + " passed, " +
           TEString::FromInt(static_cast<int>(summary.FailedCount)) + " failed (" +
           TEString::FromInt(static_cast<int>(summary.TotalChecked)) + " total)\n";

    for (size_t i = 0; i < summary.Results.size(); ++i)
    {
        const AssetValidationResult &r = summary.Results[i];
        out += r.Passed ? "[PASS] " : "[FAIL] ";
        out += r.FilePath;
        if (!r.AssetType.empty())
            out += " (" + r.AssetType + ")";
        out += "\n";

        for (size_t j = 0; j < r.Issues.size(); ++j)
        {
            const AssetValidationIssue &iss = r.Issues[j];
            out += "  - ";
            out += (iss.Severity == EAssetIssueSeverity::Error) ? "ERROR" : "WARN";
            out += " [" + iss.Code + "]: " + iss.Message + "\n";
        }
    }

    return out;
}

TEString AssetValidator::FormatReportJson(const AssetValidationSummary &summary)
{
    TEString out = "{\n";
    out += "  \"total\": " + TEString::FromInt(static_cast<int>(summary.TotalChecked)) + ",\n";
    out += "  \"passed\": " + TEString::FromInt(static_cast<int>(summary.PassedCount)) + ",\n";
    out += "  \"failed\": " + TEString::FromInt(static_cast<int>(summary.FailedCount)) + ",\n";
    out += "  \"results\": [\n";

    for (size_t i = 0; i < summary.Results.size(); ++i)
    {
        const AssetValidationResult &r = summary.Results[i];
        out += "    {\n";
        out += "      \"path\": \"" + EscapeJson(r.FilePath) + "\",\n";
        out += "      \"type\": \"" + EscapeJson(r.AssetType) + "\",\n";
        out += "      \"passed\": " + TEString(r.Passed ? "true" : "false") + ",\n";
        out += "      \"issues\": [";

        for (size_t j = 0; j < r.Issues.size(); ++j)
        {
            const AssetValidationIssue &iss = r.Issues[j];
            if (j > 0)
                out += ",";
            out += "\n        {\"severity\": \"";
            out += (iss.Severity == EAssetIssueSeverity::Error) ? "error" : "warning";
            out += "\", \"code\": \"" + EscapeJson(iss.Code) + "\", \"message\": \"" + EscapeJson(iss.Message) + "\"}";
        }
        if (!r.Issues.empty())
            out += "\n      ";
        out += "]\n    }";
        if (i + 1 < summary.Results.size())
            out += ",";
        out += "\n";
    }

    out += "  ]\n}";
    return out;
}

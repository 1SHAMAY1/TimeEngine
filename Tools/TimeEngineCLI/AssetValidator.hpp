#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

enum class EAssetIssueSeverity
{
    Warning,
    Error
};

struct AssetValidationIssue
{
    EAssetIssueSeverity Severity = EAssetIssueSeverity::Error;
    TEString Code;
    TEString Message;
};

struct AssetValidationResult
{
    TEString FilePath;
    TEString AssetType;
    bool Passed = true;
    TEArray<AssetValidationIssue> Issues;
};

struct AssetValidationSummary
{
    uint32_t TotalChecked = 0;
    uint32_t PassedCount = 0;
    uint32_t FailedCount = 0;
    TEArray<AssetValidationResult> Results;
};

class AssetValidator
{
public:
    static AssetValidationResult ValidateFile(const TEString &filePath, const TEString &engineRoot = "");
    static AssetValidationSummary ValidatePath(const TEString &targetPath, const TEString &engineRoot = "");

    static TEString FormatReportText(const AssetValidationSummary &summary);
    static TEString FormatReportJson(const AssetValidationSummary &summary);

private:
    static bool IsAssetExtension(const TEString &ext);
    static TEString GetParentDirectory(const TEString &filePath);
    static TEString GetFileExtensionLower(const TEString &filePath);
    static TEString EscapeJson(const TEString &input);
    static void CheckReferencedPaths(const TEString &content, const TEString &assetDir, const TEString &engineRoot,
                                     AssetValidationResult &result);
};

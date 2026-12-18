#pragma once
#include "TimeGUI.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "MathUtils.hpp"
#include "TEColor.hpp"

struct FlowchartNode
{
    TEString ID;
    TEString Label;
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 Size = {140.0f, 50.0f};
    bool IsDecision = false;
};

struct FlowchartEdge
{
    TEString FromID;
    TEString ToID;
    TEString Label;
};

class TE_API UIMarkdownViewer
{
public:
    UIMarkdownViewer() = default;
    ~UIMarkdownViewer() = default;

    // Render Markdown formatted buffer into current TimeGUI window
    void Render(const TEString &markdownText);

    // Render Markdown with interactive task-list checkboxes; returns true if markdownText was modified
    bool RenderInteractive(TEString &markdownText);

private:
    bool RenderInternal(TEString &markdownText, bool allowEdit);
    // Internal renderer methods
    void RenderFlowchartBlock(const TEString &flowchartCode);
    void RenderAlertBox(const TEString &alertType, const TEString &alertBody);
    void RenderTable(const TEArray<TEString> &tableLines);
    void RenderCodeBlock(const TEString &lang, const TEString &code);
};

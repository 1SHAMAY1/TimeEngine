#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "Widgets/UITextBox.hpp"

struct PredictiveMatchResult
{
    TEString Candidate;
    float Score = 0.0f; // Higher is better
    bool IsDirectMatch = false;
};

class TE_API UISearchBar
{
public:
    UISearchBar(const TEString &placeholder = "Search...", const TEString &id = "##UISearchBar");
    ~UISearchBar() = default;

    void Draw()
    {
        if (m_Visible)
            DrawSelf();
    }
    void DrawSelf();

    const TEString &GetID() const { return m_ID; }
    void SetSize(const TEVector2 &size) { m_Size = size; }
    const TEVector2 &GetSize() const { return m_Size; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsVisible() const { return m_Visible; }

    // Fuzzy & Predictive Typo-Tolerant Matching
    bool Matches(const TEString &text) const;
    static bool FuzzyMatch(const TEString &pattern, const TEString &target, float *outScore = nullptr);
    static int ComputeLevenshteinDistance(const TEString &s1, const TEString &s2);

    void Clear();
    void Focus();

    const TEString &GetQuery() const { return m_TextBox.GetText(); }
    void SetQuery(const TEString &query);

    // Candidates for Predictive Autocomplete
    void SetCandidates(const TEArray<TEString> &candidates) { m_Candidates = candidates; }
    void AddCandidate(const TEString &candidate) { m_Candidates.Add(candidate); }
    void ClearCandidates() { m_Candidates.Clear(); }

    // Per-Instance Style Overrides (delegated to inner UITextBox)
    void SetCustomBackgroundColor(const TEOption<TEVector4> &col) { m_TextBox.SetCustomBackgroundColor(col); }
    const TEOption<TEVector4> &GetCustomBackgroundColor() const { return m_TextBox.GetCustomBackgroundColor(); }

    void SetCustomBorderColor(const TEOption<TEVector4> &col) { m_TextBox.SetCustomBorderColor(col); }
    const TEOption<TEVector4> &GetCustomBorderColor() const { return m_TextBox.GetCustomBorderColor(); }

    void SetCustomTextColor(const TEOption<TEVector4> &col) { m_TextBox.SetCustomTextColor(col); }
    const TEOption<TEVector4> &GetCustomTextColor() const { return m_TextBox.GetCustomTextColor(); }

    void SetCustomCursorColor(const TEOption<TEVector4> &col) { m_TextBox.SetCustomCursorColor(col); }
    const TEOption<TEVector4> &GetCustomCursorColor() const { return m_TextBox.GetCustomCursorColor(); }

    void SetCustomRounding(const TEOption<float> &rounding) { m_TextBox.SetCustomRounding(rounding); }
    const TEOption<float> &GetCustomRounding() const { return m_TextBox.GetCustomRounding(); }

    UITextBox &GetTextBox() { return m_TextBox; }
    const UITextBox &GetTextBox() const { return m_TextBox; }

    TEFunction<void(const TEString &)> OnQueryChanged;
    TEFunction<void(const TEString &)> OnSearchSubmitted;

private:
    void DrawAutocompletePopup(const TEVector2 &anchorPos, const TEVector2 &anchorSize);

    TEString m_ID;
    TEVector2 m_Size = {0.0f, 0.0f};
    bool m_Visible = true;
    UITextBox m_TextBox;
    TEArray<TEString> m_Candidates;
    TEArray<PredictiveMatchResult> m_ActivePredictions;
    int m_SelectedPredictionIndex = -1;
    bool m_ShowPopup = false;
};

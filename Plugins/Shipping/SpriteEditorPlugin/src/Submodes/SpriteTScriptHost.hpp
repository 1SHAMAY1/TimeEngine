#pragma once

#include "../SpriteEditorUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "MathUtils.hpp"
#include "Texture.hpp"
#include "TScriptAST.hpp"
#include "TScriptInterpreter.hpp"

struct SpriteTScriptVariable
{
    TEString Name;
    TEString TypeName = "float";
    TEString KeyTypeName = "String";
    TEContainerKind Container = TEContainerKind::Single;
    TEString Category = "Default";
    TScriptValue Value = TScriptValue::Number(0.0);
    bool IsDefault = false;
};

struct SpriteTScriptTemplateEntry
{
    TEString Id;
    TEString DisplayName;
    TEString Category;
    TEString FilePath;
};

struct SpriteTScriptTransform2D
{
    TEVector2 Translate = TEVector2(0.0f, 0.0f);
    float RotationDeg = 0.0f;
    TEVector2 Scale = TEVector2(1.0f, 1.0f);
};

class SpriteTScriptHost
{
public:
    SpriteTScriptHost();
    ~SpriteTScriptHost() = default;

    static TEArray<TEString> GetReflectedMethodNames();
    static TEArray<SpriteTScriptTemplateEntry> DiscoverTemplates();

    bool Compile(const TEString &source, const TEString &assetPath = "SpriteTScript://Active");
    bool EvaluateFrame(int32 frameIdx, float timeSec, bool fullSheet = false);
    TERef<Texture2D> GetOrUploadTexture();

    void SeedDefaultVariables();
    void AddOrUpdateVariable(const SpriteTScriptVariable &var);
    void RemoveVariable(const TEString &name);

    void Clear(const TEVector4 &col);
    void SetActiveCell(int32 col, int32 row);
    void ResetActiveCell();
    void SetPixel(int32 x, int32 y, const TEVector4 &col);
    void BlendPixelAt(int32 x, int32 y, const TEVector4 &col, float opacity, int32 mode);
    TEVector4 GetPixel(int32 x, int32 y) const;
    void DrawLine(int32 x0, int32 y0, int32 x1, int32 y1, const TEVector4 &col, int32 thickness = 1);
    void DrawRect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &col, bool filled = true);
    void DrawRoundedRect(int32 x, int32 y, int32 w, int32 h, float r, const TEVector4 &col, bool filled = true);
    void DrawEllipse(float cx, float cy, float rx, float ry, const TEVector4 &col, bool filled = true);
    void DrawNineSlice(int32 x, int32 y, int32 w, int32 h, int32 left, int32 right, int32 top, int32 bottom,
                       const TEVector4 &fillCol, const TEVector4 &borderCol);
    void DrawShadedRect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &baseCol, float lightX, float lightY,
                        bool innerSeam);
    void DrawShadedRoundedRect(int32 x, int32 y, int32 w, int32 h, float r, const TEVector4 &baseCol, float lightX,
                               float lightY, bool innerSeam);
    void DrawShadedEllipse(float cx, float cy, float rx, float ry, const TEVector4 &baseCol, float lightX,
                           float lightY, bool innerSeam);
    void DrawShadedCapsule(float x0, float y0, float x1, float y1, float r0, float r1, const TEVector4 &baseCol,
                           float lightX, float lightY, bool innerSeam);
    void DrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, const TEVector4 &col,
                      bool filled = true);
    void DrawShadedQuad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3,
                        const TEVector4 &baseCol, float lightX, float lightY, bool innerSeam);
    void DrawBevelRect(int32 x, int32 y, int32 w, int32 h, float r, const TEVector4 &fillCol,
                       const TEVector4 &topHighlight, const TEVector4 &bottomShadow, const TEVector4 &borderCol);
    void FloodFill(int32 sx, int32 sy, const TEVector4 &fillCol);

    bool IsValid() const { return m_Valid; }
    int32 GetWidth() const { return m_Width; }
    int32 GetHeight() const { return m_Height; }
    int32 GetBufferWidth() const { return m_BufWidth; }
    int32 GetBufferHeight() const { return m_BufHeight; }
    int32 GetTotalFrames() const { return Max(1, m_TotalFrames); }
    int32 GetFrame() const { return m_Frame; }
    int32 GetSeed() const { return m_Seed; }
    float GetFPS() const { return m_FPS; }
    int32 GetCols() const { return Max(1, m_Cols); }
    int32 GetRows() const { return Max(1, m_Rows); }
    SpriteNineSliceMargins GetNineSlice() const;
    bool IsSmoothShading() const { return m_SmoothShading; }
    float GetRimStrength() const { return m_RimStrength; }
    TEVector4 GetBaseColor() const { return m_BaseColor; }
    TEVector4 GetOutlineColor() const { return m_OutlineColor; }
    TEArray<TEVector4> &GetPixelBufferMutable() { return m_Buffer; }
    const TEArray<TEVector4> &GetPixelBuffer() const { return m_Buffer; }
    const TEArray<TEString> &GetErrors() const { return m_Errors; }
    int32 GetErrorLine() const { return m_ErrorLine; }
    TEArray<SpriteTScriptVariable> &GetVariables() { return m_Variables; }
    const TEArray<SpriteTScriptVariable> &GetVariables() const { return m_Variables; }

private:
    static TEVector4 ToColor(const TScriptValue &v, const TEVector4 &fallback = TEVector4(1, 1, 1, 1));
    void PushVariablesToInterpreter();
    void PullVariablesFromInterpreter();
    void SyncHostFieldsFromVariables();

    TERef<TScriptProgram> m_Program;
    TScriptInterpreter m_Interpreter;
    TEString m_Source;
    TEArray<TEString> m_Errors;
    int32 m_ErrorLine = 0;
    bool m_Valid = false;

    int32 m_Width = 32;
    int32 m_Height = 32;
    int32 m_BufWidth = 32;
    int32 m_BufHeight = 32;
    int32 m_Frame = 0;
    int32 m_TotalFrames = 8;
    float m_Time = 0.0f;
    float m_FPS = 12.0f;
    int32 m_Seed = 1337;
    int32 m_Cols = 4;
    int32 m_Rows = 2;
    int32 m_CellOffsetX = 0;
    int32 m_CellOffsetY = 0;
    bool m_EvaluatingSheet = false;
    SpriteNineSliceMargins m_NineSlice;
    TEVector4 m_BgColor = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);
    TEVector4 m_OutlineColor = TEVector4(0.08f, 0.08f, 0.12f, 1.0f);
    TEVector4 m_BaseColor = TEVector4(0.61f, 0.64f, 0.69f, 1.0f);
    float m_RimStrength = 0.25f;
    bool m_SmoothShading = true;

    SpriteTScriptTransform2D m_CurrentTransform;
    TEArray<SpriteTScriptTransform2D> m_TransformStack;
    TEArray<SpriteTScriptVariable> m_Variables;
    TEArray<TEVector4> m_Buffer;
    TERef<Texture2D> m_PreviewTexture = nullptr;
    bool m_TextureDirty = true;
};

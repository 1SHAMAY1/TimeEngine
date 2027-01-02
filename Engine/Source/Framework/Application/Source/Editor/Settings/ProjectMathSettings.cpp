#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "MathEngine.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static MathBackendType s_SelectedMathBackend = MathBackendType::GLM;

static void DrawProjectMathSettings()
{
    TimeGUIToolkit::SectionHeader("Math Engine Backend Configuration");

    static const TEArray<TEString> s_Backends = {"GLM (OpenGL Mathematics)", "Custom Math Library (SIMD/NEON/AVX2)"};

    int currentIdx = (s_SelectedMathBackend == MathBackendType::GLM) ? 0 : 1;
    if (TimeGUI::Combo("Active Math Backend", &currentIdx, s_Backends))
    {
        s_SelectedMathBackend = (currentIdx == 0) ? MathBackendType::GLM : MathBackendType::Custom;
        MathEngine::Get().SetBackend(s_SelectedMathBackend);
    }

    TimeGUI::Spacing(4.0f);
    TimeGUI::TextMuted("Note: Custom Math backend provides optimized SIMD/AVX kernels.");
}

static SettingsPageComponent BuildProjectMathSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Core.Math";
    page.Category = "Core";
    page.DisplayName = "Math Engine & Backend";
    page.Tooltip = "Select active SIMD/GLM math backend";
    page.Order = 70;
    page.CustomDrawFn = DrawProjectMathSettings;
    page.ResetToDefaultsFn = []()
    {
        s_SelectedMathBackend = MathBackendType::GLM;
        MathEngine::Get().SetBackend(s_SelectedMathBackend);
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectMathSettings, BuildProjectMathSettingsPage);

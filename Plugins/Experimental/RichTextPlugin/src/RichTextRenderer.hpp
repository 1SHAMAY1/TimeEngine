#pragma once

#include "FontAsset.hpp"
#include "RichTextLayout.hpp"
#include "RichTextTypes.hpp"

class RichTextRenderer
{
public:
    RichTextRenderer() = default;

    /// Renders animated rich text directly into an ImGui/TimeGUI canvas with mouse hover/click callbacks
    static void DrawToTimeGUI(const RichTextLayoutResult &layout, const TERef<FontAsset> &font,
                              const TEVector2 &screenPos,
                              const TEFunction<void(const TEString &)> &onLinkClicked = nullptr);
};

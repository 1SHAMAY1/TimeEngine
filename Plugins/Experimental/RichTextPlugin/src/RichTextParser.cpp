#include "RichTextParser.hpp"

TEColor RichTextParser::ParseColor(const TEString &colorStr)
{
    TEString str = colorStr;
    if (!str.IsEmpty() && str[0] == '#')
    {
        str = str.Substr(1);
        auto parseHex = [](const TEString &s) -> uint32_t
        {
            uint32_t val = 0;
            for (size_t c = 0; c < s.Length(); ++c)
            {
                char ch = s[c];
                uint32_t d = 0;
                if (ch >= '0' && ch <= '9')
                    d = static_cast<uint32_t>(ch - '0');
                else if (ch >= 'a' && ch <= 'f')
                    d = static_cast<uint32_t>(10 + (ch - 'a'));
                else if (ch >= 'A' && ch <= 'F')
                    d = static_cast<uint32_t>(10 + (ch - 'A'));
                val = (val << 4) | d;
            }
            return val;
        };

        if (str.Length() == 6)
        {
            uint32_t hexVal = parseHex(str);
            float r = ((hexVal >> 16) & 0xFF) / 255.0f;
            float g = ((hexVal >> 8) & 0xFF) / 255.0f;
            float b = (hexVal & 0xFF) / 255.0f;
            return TEColor(r, g, b, 1.0f);
        }
        else if (str.Length() == 8)
        {
            uint32_t hexVal = parseHex(str);
            float r = ((hexVal >> 24) & 0xFF) / 255.0f;
            float g = ((hexVal >> 16) & 0xFF) / 255.0f;
            float b = ((hexVal >> 8) & 0xFF) / 255.0f;
            float a = (hexVal & 0xFF) / 255.0f;
            return TEColor(r, g, b, a);
        }
    }

    // Named colors
    TEString lower = str.ToLower();
    if (lower == "red")
        return TEColor(1.0f, 0.0f, 0.0f, 1.0f);
    if (lower == "green")
        return TEColor(0.0f, 1.0f, 0.0f, 1.0f);
    if (lower == "blue")
        return TEColor(0.0f, 0.4f, 1.0f, 1.0f);
    if (lower == "yellow" || lower == "gold")
        return TEColor(1.0f, 0.84f, 0.0f, 1.0f);
    if (lower == "cyan")
        return TEColor(0.0f, 1.0f, 1.0f, 1.0f);
    if (lower == "magenta" || lower == "pink")
        return TEColor(1.0f, 0.2f, 0.8f, 1.0f);
    if (lower == "white")
        return TEColor(1.0f, 1.0f, 1.0f, 1.0f);
    if (lower == "black")
        return TEColor(0.0f, 0.0f, 0.0f, 1.0f);
    if (lower == "gray" || lower == "grey")
        return TEColor(0.5f, 0.5f, 0.5f, 1.0f);
    if (lower == "orange")
        return TEColor(1.0f, 0.5f, 0.0f, 1.0f);

    return TEColor(1.0f, 1.0f, 1.0f, 1.0f);
}

static void ParseAttributes(const TEString &attrStr, TEMap<TEString, TEString> &outAttrs)
{
    TEArray<TEString> tokens = attrStr.Split(' ');
    for (const auto &token : tokens)
    {
        int eqPos = token.Find("=");
        if (eqPos != -1)
        {
            TEString k = token.Substr(0, static_cast<size_t>(eqPos));
            TEString v = token.Substr(static_cast<size_t>(eqPos + 1));
            if (v.Length() >= 2 && (v[0] == '"' || v[0] == '\'') && v[v.Length() - 1] == v[0])
                v = v.Substr(1, v.Length() - 2);
            outAttrs[k] = v;
        }
    }
}

TEArray<RichTextSpan> RichTextParser::Parse(const TEString &markupText, const TERef<RichTextTable> &styleTable,
                                            const RichTextStyle &defaultStyle,
                                            const TEMap<TEString, TEString> &variables)
{
    // Step 1: Dynamic Localization Resolution
    TEString localized = markupText.ResolveLocalized();

    // Step 2: Dynamic Placeholder Formatting
    TEString resolvedText = localized;
    variables.ForEach([&resolvedText](const TEString &k, const TEString &v)
                      { resolvedText = resolvedText.Replace("{" + k + "}", v); });

    TEArray<RichTextSpan> spans;
    TEArray<RichTextStyle> styleStack;
    styleStack.Add(defaultStyle);

    TEArray<ERichTextAlign> alignStack;
    alignStack.Add(ERichTextAlign::Left);

    TEString currentBuffer;
    const TEString &src = resolvedText;
    size_t i = 0;

    auto flushBuffer = [&]()
    {
        if (!currentBuffer.IsEmpty())
        {
            RichTextSpan span;
            span.Text = currentBuffer;
            span.Style = styleStack.Last();
            span.Alignment = alignStack.Last();
            span.IsIcon = false;
            spans.Add(span);
            currentBuffer.Clear();
        }
    };

    while (i < src.Length())
    {
        // Handle escaped characters \< or \>
        if (src[i] == '\\' && i + 1 < src.Length() && (src[i + 1] == '<' || src[i + 1] == '>'))
        {
            currentBuffer += src[i + 1];
            i += 2;
            continue;
        }

        // Tag open
        if (src[i] == '<')
        {
            int closePos = src.Find(">", static_cast<int>(i + 1));
            if (closePos != -1)
            {
                flushBuffer();
                TEString tagContent = src.Substr(i + 1, static_cast<size_t>(closePos) - (i + 1));
                i = static_cast<size_t>(closePos) + 1;

                if (tagContent.IsEmpty())
                    continue;

                // Closing tag
                if (tagContent[0] == '/')
                {
                    if (styleStack.Num() > 1)
                        styleStack.PopBack();
                    if (alignStack.Num() > 1)
                        alignStack.PopBack();
                    continue;
                }

                // Self-closing or opening tag
                RichTextStyle currentStyle = styleStack.Last();
                ERichTextAlign currentAlign = alignStack.Last();

                // Style Preset Tag: <style="Header"> or <Header>
                if (tagContent.Find("style=") == 0)
                {
                    TEString styleName = tagContent.Substr(6);
                    if (styleName.Length() >= 2 && (styleName[0] == '"' || styleName[0] == '\''))
                        styleName = styleName.Substr(1, styleName.Length() - 2);

                    if (styleTable && styleTable->HasStyle(styleName))
                    {
                        currentStyle = styleTable->GetStyle(styleName, currentStyle);
                    }
                    styleStack.Add(currentStyle);
                }
                else if (tagContent == "b")
                {
                    currentStyle.Bold = true;
                    styleStack.Add(currentStyle);
                }
                else if (tagContent == "i")
                {
                    currentStyle.Italic = true;
                    styleStack.Add(currentStyle);
                }
                else if (tagContent == "u")
                {
                    currentStyle.Underline = true;
                    styleStack.Add(currentStyle);
                }
                else if (tagContent == "s")
                {
                    currentStyle.Strikethrough = true;
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("color=") == 0)
                {
                    TEString colVal = tagContent.Substr(6);
                    if (colVal.Length() >= 2 && (colVal[0] == '"' || colVal[0] == '\''))
                        colVal = colVal.Substr(1, colVal.Length() - 2);
                    currentStyle.TextColor = ParseColor(colVal);
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("size=") == 0 || tagContent.Find("scale=") == 0)
                {
                    int eqPos = tagContent.Find("=");
                    float val = tagContent.Substr(static_cast<size_t>(eqPos + 1)).ToFloat();
                    if (tagContent.Find("size=") == 0)
                        currentStyle.FontSize = val;
                    else
                        currentStyle.Scale = val;
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("font=") == 0)
                {
                    TEString fontName = tagContent.Substr(5);
                    if (fontName.Length() >= 2 && (fontName[0] == '"' || fontName[0] == '\''))
                        fontName = fontName.Substr(1, fontName.Length() - 2);
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("align=") == 0)
                {
                    TEString alignVal = tagContent.Substr(6);
                    if (alignVal == "center")
                        currentAlign = ERichTextAlign::Center;
                    else if (alignVal == "right")
                        currentAlign = ERichTextAlign::Right;
                    else if (alignVal == "justify")
                        currentAlign = ERichTextAlign::Justify;
                    else
                        currentAlign = ERichTextAlign::Left;
                    alignStack.Add(currentAlign);
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("link=") == 0)
                {
                    TEString linkVal = tagContent.Substr(5);
                    if (linkVal.Length() >= 2 && (linkVal[0] == '"' || linkVal[0] == '\''))
                        linkVal = linkVal.Substr(1, linkVal.Length() - 2);
                    currentStyle.LinkID = linkVal;
                    currentStyle.Underline = true;
                    currentStyle.TextColor = TEColor(0.2f, 0.6f, 1.0f, 1.0f);
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("wave") == 0)
                {
                    currentStyle.Effect = ERichTextEffect::Wave;
                    TEMap<TEString, TEString> attrs;
                    ParseAttributes(tagContent, attrs);
                    if (attrs.Contains("amp"))
                        currentStyle.EffectParams.x = attrs["amp"].ToFloat();
                    if (attrs.Contains("speed"))
                        currentStyle.EffectParams.y = attrs["speed"].ToFloat();
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("shake") == 0)
                {
                    currentStyle.Effect = ERichTextEffect::Shake;
                    TEMap<TEString, TEString> attrs;
                    ParseAttributes(tagContent, attrs);
                    if (attrs.Contains("intensity"))
                        currentStyle.EffectParams.x = attrs["intensity"].ToFloat();
                    if (attrs.Contains("speed"))
                        currentStyle.EffectParams.y = attrs["speed"].ToFloat();
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("rainbow") == 0)
                {
                    currentStyle.Effect = ERichTextEffect::Rainbow;
                    TEMap<TEString, TEString> attrs;
                    ParseAttributes(tagContent, attrs);
                    if (attrs.Contains("speed"))
                        currentStyle.EffectParams.x = attrs["speed"].ToFloat();
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("typewriter") == 0)
                {
                    currentStyle.Effect = ERichTextEffect::Typewriter;
                    TEMap<TEString, TEString> attrs;
                    ParseAttributes(tagContent, attrs);
                    if (attrs.Contains("speed"))
                        currentStyle.EffectParams.x = attrs["speed"].ToFloat();
                    styleStack.Add(currentStyle);
                }
                else if (tagContent.Find("icon=") == 0 || tagContent.Find("sprite=") == 0)
                {
                    int eqPos = tagContent.Find("=");
                    TEString iconName = tagContent.Substr(static_cast<size_t>(eqPos + 1));
                    if (iconName.Length() >= 2 && (iconName[0] == '"' || iconName[0] == '\''))
                        iconName = iconName.Substr(1, iconName.Length() - 2);

                    RichTextSpan iconSpan;
                    iconSpan.Text = iconName;
                    iconSpan.Style = currentStyle;
                    iconSpan.Style.SpriteName = iconName;
                    iconSpan.Alignment = currentAlign;
                    iconSpan.IsIcon = true;
                    spans.Add(iconSpan);
                }
                else if (styleTable && styleTable->HasStyle(tagContent))
                {
                    // Direct style alias tag: e.g. <Header>
                    currentStyle = styleTable->GetStyle(tagContent, currentStyle);
                    styleStack.Add(currentStyle);
                }
                else
                {
                    // Unknown tag, keep style stack level
                    styleStack.Add(currentStyle);
                }
                continue;
            }
        }

        currentBuffer += src[i];
        ++i;
    }

    flushBuffer();
    return spans;
}

TEString RichTextParser::StripTags(const TEString &markupText)
{
    TEString result;
    const TEString &src = markupText;
    bool insideTag = false;

    for (size_t i = 0; i < src.Length(); ++i)
    {
        if (src[i] == '\\' && i + 1 < src.Length() && (src[i + 1] == '<' || src[i + 1] == '>'))
        {
            result += src[i + 1];
            ++i;
            continue;
        }

        if (src[i] == '<')
        {
            insideTag = true;
            continue;
        }
        if (src[i] == '>')
        {
            insideTag = false;
            continue;
        }

        if (!insideTag)
        {
            result += src[i];
        }
    }

    return result;
}

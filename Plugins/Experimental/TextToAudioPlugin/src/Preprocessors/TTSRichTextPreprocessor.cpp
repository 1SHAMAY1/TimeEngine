#include "TTSRichTextPreprocessor.hpp"

#if defined(TE_HAS_PLUGIN_RICHTEXTPLUGIN) || defined(TE_PLUGIN_RICHTEXTPLUGIN)
#include "../../../RichTextPlugin/src/RichTextParser.hpp"
#endif

TEString TTSRichTextPreprocessor::StripAllTags(const TEString &input)
{
    TEString clean;
    bool inTag = false;
    for (size_t i = 0; i < input.Num(); ++i)
    {
        char c = input[i];
        if (c == '<')
        {
            inTag = true;
        }
        else if (c == '>')
        {
            inTag = false;
        }
        else if (!inTag)
        {
            clean.Append(c);
        }
    }
    return clean;
}

static TEString ExtractAttributeValue(const TEString &tagContent, const TEString &key)
{
    int keyPos = tagContent.Find(key + "=", ESearchCase::IgnoreCase);
    if (keyPos < 0)
        return "";

    size_t valStart = static_cast<size_t>(keyPos) + key.Num() + 1;
    if (valStart >= tagContent.Num())
        return "";

    char quote = tagContent[valStart];
    if (quote == '"' || quote == '\'')
    {
        valStart++;
        int endQuote = tagContent.Find(TEString(&quote, 1), ESearchCase::CaseSensitive, ESearchDir::FromStart,
                                       static_cast<int>(valStart));
        if (endQuote >= 0)
        {
            return tagContent.Mid(valStart, endQuote - static_cast<int>(valStart));
        }
        return tagContent.Mid(valStart);
    }
    else
    {
        int spacePos =
            tagContent.Find(" ", ESearchCase::CaseSensitive, ESearchDir::FromStart, static_cast<int>(valStart));
        if (spacePos >= 0)
        {
            return tagContent.Mid(valStart, spacePos - static_cast<int>(valStart));
        }
        return tagContent.Mid(valStart);
    }
}

TEString TTSRichTextPreprocessor::CompileToSSML(const TEString &input)
{
    TEString ssml = "<speak version=\"1.0\" xmlns=\"http://www.w3.org/2001/10/synthesis\" xml:lang=\"en-US\">";

    size_t i = 0;
    while (i < input.Num())
    {
        if (input[i] == '<')
        {
            int closePos = input.Find(">", ESearchCase::CaseSensitive, ESearchDir::FromStart, static_cast<int>(i));
            if (closePos >= 0)
            {
                TEString tagContent = input.Mid(i + 1, closePos - i - 1);
                i = closePos + 1;

                // Process Acoustic Tags:
                // 1. Pause / Break / Stop
                if (tagContent.StartsWith("pause") || tagContent.StartsWith("break") || tagContent.StartsWith("stop"))
                {
                    TEString timeVal = ExtractAttributeValue(tagContent, "time");
                    if (timeVal.IsEmpty())
                        timeVal = ExtractAttributeValue(tagContent, "duration");

                    if (!timeVal.IsEmpty())
                    {
                        bool isSeconds = timeVal.EndsWith("s") && !timeVal.EndsWith("ms");
                        int64_t ms = timeVal.ToInt64();
                        if (isSeconds)
                            ms *= 1000;

                        ssml += "<silence msec=\"" + TEString::FromInt64(ms) + "\"/>";
                    }
                    else
                    {
                        ssml += "<silence msec=\"500\"/>";
                    }
                }
                // 2. Pitch
                else if (tagContent.StartsWith("pitch") && !tagContent.StartsWith("/"))
                {
                    TEString val = ExtractAttributeValue(tagContent, "value");
                    if (!val.IsEmpty())
                    {
                        ssml += "<prosody pitch=\"" + val + "\">";
                    }
                }
                else if (tagContent == "/pitch")
                {
                    ssml += "</prosody>";
                }
                // 3. Rate / Speed
                else if ((tagContent.StartsWith("rate") || tagContent.StartsWith("speed")) &&
                         !tagContent.StartsWith("/"))
                {
                    TEString val = ExtractAttributeValue(tagContent, "value");
                    if (!val.IsEmpty())
                    {
                        ssml += "<prosody rate=\"" + val + "\">";
                    }
                }
                else if (tagContent == "/rate" || tagContent == "/speed")
                {
                    ssml += "</prosody>";
                }
                // 4. Volume
                else if (tagContent.StartsWith("volume") && !tagContent.StartsWith("/"))
                {
                    TEString val = ExtractAttributeValue(tagContent, "value");
                    if (!val.IsEmpty())
                    {
                        ssml += "<prosody volume=\"" + val + "\">";
                    }
                }
                else if (tagContent == "/volume")
                {
                    ssml += "</prosody>";
                }
                // 5. Emphasis
                else if (tagContent.StartsWith("emphasis"))
                {
                    ssml += "<emph>";
                }
                else if (tagContent == "/emphasis")
                {
                    ssml += "</emph>";
                }
                // 6. Voice / Accent
                else if ((tagContent.StartsWith("voice") || tagContent.StartsWith("accent")) &&
                         !tagContent.StartsWith("/"))
                {
                    TEString val = ExtractAttributeValue(tagContent, "name");
                    if (val.IsEmpty())
                        val = ExtractAttributeValue(tagContent, "value");

                    if (!val.IsEmpty())
                    {
                        ssml += "<voice required=\"Name=" + val + "\">";
                    }
                }
                else if (tagContent == "/voice" || tagContent == "/accent")
                {
                    ssml += "</voice>";
                }
                // All other visual tags are stripped
                continue;
            }
        }

        ssml.Append(input[i]);
        i++;
    }

    ssml += "</speak>";
    return ssml;
}

TTSProcessedSpeech TTSRichTextPreprocessor::ProcessText(const TEString &input)
{
    TTSProcessedSpeech result;
    result.PlainText = StripAllTags(input);

    bool hasAcoustic = (input.Contains("<pause") || input.Contains("<break") || input.Contains("<stop") ||
                        input.Contains("<pitch") || input.Contains("<rate") || input.Contains("<speed") ||
                        input.Contains("<volume") || input.Contains("<accent") || input.Contains("<voice") ||
                        input.Contains("<emphasis") || input.Contains("<whisper"));

    result.HasAcousticMarkup = hasAcoustic;
    if (hasAcoustic)
    {
        result.SSMLText = CompileToSSML(input);
    }
    else
    {
        result.SSMLText = result.PlainText;
    }

    return result;
}

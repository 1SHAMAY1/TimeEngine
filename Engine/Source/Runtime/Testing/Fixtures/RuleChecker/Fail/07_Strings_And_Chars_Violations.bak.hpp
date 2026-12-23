#pragma once

class TestStringsAndCharsViolations
{
public:
    std::string s1;
    std::wstring s2;
    std::u8string s3;
    std::u16string s4;
    std::u32string s5;
    std::basic_string<char> s6;

    char m_Buffer[256];
    char m_Path[MAX_PATH];
    unsigned char *m_RawBytes;
    uint8_t *m_RawUint8;
    TEArray<char> m_CharArray;
    TEArray<const char> m_ConstCharArray;

    char32_t c32;
    char16_t c16;
    char8_t c8;
    wchar_t cw;
};

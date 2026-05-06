#include "engine/pinyin.h"

#include <windows.h>

#include <cwctype>

static void AppendAscii(std::string& out, wchar_t ch) {
    if (ch >= L'A' && ch <= L'Z') {
        out.push_back(static_cast<char>(ch - L'A' + L'a'));
    } else if (ch >= L'a' && ch <= L'z') {
        out.push_back(static_cast<char>(ch));
    } else if (ch == L' ') {
        return;
    } else if (ch == L'\'') {
        return;
    } else if (ch >= L'0' && ch <= L'9') {
        return;
    } else if (ch == L'ü' || ch == L'ǖ' || ch == L'ǘ' || ch == L'ǚ' || ch == L'ǜ') {
        out.push_back('v');
    } else if (ch == L'Ü') {
        out.push_back('v');
    } else if (ch == L':' ) {
        return;
    } else {
        // Keep ASCII punctuation only when it is useful for pinyin input.
        if (ch < 128 && std::iswalpha(ch)) {
            out.push_back(static_cast<char>(std::towlower(ch)));
        }
    }
}

std::string NormalizePinyinKey(const std::wstring& pinyin) {
    std::string key;
    key.reserve(pinyin.size());

    for (wchar_t ch : pinyin) {
        AppendAscii(key, std::towlower(ch));
    }

    return key;
}

bool IsPinyinCommitKey(wchar_t ch) {
    return ch == L' ' || ch == L'\r' || ch == L'\n' || ch == L'\t';
}

bool IsPinyinBufferChar(wchar_t ch) {
    if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z')) {
        return true;
    }

    switch (ch) {
    case L'\'': 
    case L'-':
    case L'ü':
    case L'Ü':
    case L'ǖ':
    case L'ǘ':
    case L'ǚ':
    case L'ǜ':
        return true;
    default:
        return false;
    }
}

wchar_t VirtualKeyToChar(WPARAM vk) {
    if (vk >= 'A' && vk <= 'Z') {
        return static_cast<wchar_t>(vk);
    }
    if (vk >= '0' && vk <= '9') {
        return static_cast<wchar_t>(vk);
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        return static_cast<wchar_t>(L'0' + (vk - VK_NUMPAD0));
    }

    switch (vk) {
    case VK_OEM_7:
        return L'\'';
    case VK_OEM_MINUS:
        return L'-';
    case VK_SPACE:
        return L' ';
    case VK_RETURN:
        return L'\r';
    case VK_BACK:
        return L'\b';
    case VK_ESCAPE:
        return L'\x1b';
    default:
        return 0;
    }
}

#pragma once

#include <string>

std::string NormalizePinyinKey(const std::wstring& pinyin);
bool IsPinyinCommitKey(wchar_t ch);
bool IsPinyinBufferChar(wchar_t ch);
wchar_t VirtualKeyToChar(WPARAM vk);


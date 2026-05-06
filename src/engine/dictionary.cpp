#include "engine/dictionary.h"

#include "engine/pinyin.h"
#include "engine/unicode.h"

#include <algorithm>
#include <fstream>
#include <cwctype>
#include <filesystem>

#include <windows.h>

namespace {

std::wstring Trim(const std::wstring& text) {
    std::size_t begin = 0;
    while (begin < text.size() && iswspace(text[begin])) {
        ++begin;
    }

    std::size_t end = text.size();
    while (end > begin && iswspace(text[end - 1])) {
        --end;
    }

    return text.substr(begin, end - begin);
}

bool StartsWith(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() &&
           std::equal(prefix.begin(), prefix.end(), value.begin());
}

std::wstring MakePinyinWideKey(const std::wstring& pinyin) {
    std::wstring result;
    result.reserve(pinyin.size());
    for (wchar_t ch : pinyin) {
        if (ch == L' ' || ch == L'\'' || ch == L'-' || (ch >= L'0' && ch <= L'9')) {
            continue;
        }

        switch (ch) {
        case L'ü':
        case L'ǖ':
        case L'ǘ':
        case L'ǚ':
        case L'ǜ':
        case L'Ü':
            result.push_back(L'v');
            break;
        default:
            result.push_back(static_cast<wchar_t>(towlower(ch)));
            break;
        }
    }
    return result;
}

} // namespace

bool CedictDictionary::ParseLine(const std::wstring& line, DictionaryEntry* out) {
    if (!out) {
        return false;
    }

    const std::wstring trimmed = Trim(line);
    if (trimmed.empty() || trimmed[0] == L'#' || trimmed[0] == L'!') {
        return false;
    }

    const std::size_t first_space = trimmed.find(L' ');
    if (first_space == std::wstring::npos) {
        return false;
    }

    const std::size_t second_space = trimmed.find(L' ', first_space + 1);
    if (second_space == std::wstring::npos) {
        return false;
    }

    const std::size_t open_bracket = trimmed.find(L'[', second_space + 1);
    const std::size_t close_bracket = trimmed.find(L']', open_bracket + 1);
    if (open_bracket == std::wstring::npos || close_bracket == std::wstring::npos) {
        return false;
    }

    out->traditional = Trim(trimmed.substr(0, first_space));
    out->simplified = Trim(trimmed.substr(first_space + 1, second_space - first_space - 1));
    out->pinyin = Trim(trimmed.substr(open_bracket + 1, close_bracket - open_bracket - 1));
    out->normalized_key = WideToUtf8(MakePinyinWideKey(out->pinyin));
    return !out->traditional.empty() && !out->normalized_key.empty();
}

void CedictDictionary::RebuildPrefixIndex() {
    sorted_keys_.clear();
    sorted_keys_.reserve(exact_.size());
    for (const auto& pair : exact_) {
        sorted_keys_.push_back(pair.first);
    }
    std::sort(sorted_keys_.begin(), sorted_keys_.end());
}

bool CedictDictionary::LoadFromFile(const std::wstring& path, std::wstring* error_message) {
    exact_.clear();
    sorted_keys_.clear();
    loaded_ = false;

    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file.is_open()) {
        if (error_message) {
            *error_message = std::wstring(L"Could not open dictionary: ") + path;
        }
        return false;
    }

    std::string line_utf8;
    std::wstring line_wide;

    while (std::getline(file, line_utf8)) {
        line_wide = Utf8ToWide(line_utf8);
        if (line_wide.empty()) {
            continue;
        }

        DictionaryEntry entry;
        if (!ParseLine(line_wide, &entry)) {
            continue;
        }

        auto& bucket = exact_[entry.normalized_key];
        if (std::find(bucket.begin(), bucket.end(), entry.traditional) == bucket.end()) {
            bucket.push_back(entry.traditional);
        }
    }

    RebuildPrefixIndex();
    loaded_ = !exact_.empty();

    if (!loaded_ && error_message) {
        *error_message = L"Dictionary did not produce any searchable entries.";
    }

    return loaded_;
}

std::vector<std::wstring> CedictDictionary::Lookup(const std::string& normalized_input, std::size_t max_results) const {
    std::vector<std::wstring> results;
    if (normalized_input.empty() || exact_.empty()) {
        return results;
    }

    auto append_unique = [&results](const std::vector<std::wstring>& candidates) {
        for (const auto& candidate : candidates) {
            if (std::find(results.begin(), results.end(), candidate) == results.end()) {
                results.push_back(candidate);
            }
        }
    };

    const auto exact_it = exact_.find(normalized_input);
    if (exact_it != exact_.end()) {
        append_unique(exact_it->second);
    }

    const auto prefix_begin = std::lower_bound(sorted_keys_.begin(), sorted_keys_.end(), normalized_input);
    for (auto it = prefix_begin; it != sorted_keys_.end(); ++it) {
        if (!StartsWith(*it, normalized_input)) {
            break;
        }
        const auto bucket_it = exact_.find(*it);
        if (bucket_it != exact_.end()) {
            append_unique(bucket_it->second);
        }
        if (results.size() >= max_results) {
            break;
        }
    }

    if (results.size() > max_results) {
        results.resize(max_results);
    }

    return results;
}

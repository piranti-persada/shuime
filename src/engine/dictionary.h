#pragma once

#include <string>
#include <unordered_map>
#include <vector>

struct DictionaryEntry {
    std::wstring traditional;
    std::wstring simplified;
    std::wstring pinyin;
    std::string normalized_key;
};

class CedictDictionary {
public:
    bool LoadFromFile(const std::wstring& path, std::wstring* error_message);
    std::vector<std::wstring> Lookup(const std::string& normalized_input, std::size_t max_results = 20) const;
    bool IsLoaded() const { return loaded_; }

private:
    static bool ParseLine(const std::wstring& line, DictionaryEntry* out);
    void RebuildPrefixIndex();

    std::unordered_map<std::string, std::vector<std::wstring>> exact_;
    std::vector<std::string> sorted_keys_;
    bool loaded_ = false;
};


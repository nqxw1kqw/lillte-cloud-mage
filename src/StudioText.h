#pragma once
#include <filesystem>
#include <string_view>

// Bảng chữ dùng chung; game và công cụ giữ lựa chọn ngôn ngữ độc lập.
class StudioText
{
public:
    bool japanese() const { return japanese_; }
    void setJapanese(bool japanese) { japanese_=japanese; }
    const wchar_t* get(const wchar_t* vietnamese) const;
    const wchar_t* game(const wchar_t* japanese) const;
    bool load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
    static bool matchesSearch(std::wstring_view value, std::wstring_view query);
private:
    static const wchar_t* translate(const wchar_t* text,bool toJapanese);
    bool japanese_=false;
};

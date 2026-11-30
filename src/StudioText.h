#pragma once
#include <filesystem>

// Ngôn ngữ của công cụ, độc lập với dữ liệu cảnh và tên người dùng đặt.
class StudioText
{
public:
    bool japanese() const { return japanese_; }
    void setJapanese(bool japanese) { japanese_=japanese; }
    const wchar_t* get(const wchar_t* vietnamese) const;
    bool load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path) const;
private:
    bool japanese_=false;
};

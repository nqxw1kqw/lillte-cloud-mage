#pragma once
#include <filesystem>
#include <string>
#include <array>
#include "Config.h"

// Một dự án chỉ giữ dữ liệu; editor và game dùng cùng bộ đọc này.
class EngineProject
{
public:
    std::filesystem::path file,scene=Config::Editor::PROJECT_SCENE;
    std::wstring name=Config::GAME_TITLE;
    int seed=42,startStair=1;
    float hour=12;
    bool load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path);
    std::filesystem::path root() const { return file.parent_path(); }
    std::filesystem::path sceneFile() const { return root()/scene; }
    const wchar_t* error() const { return error_; }
    static bool relativePath(const std::filesystem::path& path);
private:
    const wchar_t* error_=L"";
};

class AssetLibrary
{
public:
    struct Asset { std::filesystem::path relative; std::wstring label; };
    bool scan(const std::filesystem::path& root);
    int count() const { return count_; }
    const Asset& at(int index) const { return assets_[static_cast<size_t>(index)]; }
    int textureCount() const { return textureCount_; }
    const Asset& textureAt(int index) const { return textures_[static_cast<size_t>(index)]; }
    int materialCount() const { return materialCount_; }
    const Asset& materialAt(int index) const { return materials_[static_cast<size_t>(index)]; }
    int prefabCount() const { return prefabCount_; }
    const Asset& prefabAt(int index) const { return prefabs_[static_cast<size_t>(index)]; }
    static bool imageExtension(const std::filesystem::path& path);
private:
    std::array<Asset,Config::Editor::MAX_ASSETS> assets_{};
    int count_=0;
    std::array<Asset,Config::Editor::MAX_ASSETS> textures_{};
    int textureCount_=0,materialCount_=0;
    std::array<Asset,Config::Editor::MAX_ASSETS> materials_{};
    int prefabCount_=0;
    std::array<Asset,Config::Editor::MAX_ASSETS> prefabs_{};
};

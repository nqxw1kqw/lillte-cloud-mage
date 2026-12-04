#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <array>
#include <vector>
#include "Config.h"

// Một dự án chỉ giữ dữ liệu; editor và game dùng cùng bộ đọc này.
class EngineProject
{
public:
    enum class Kind { ThreeD, TwoD };
    enum class Runtime2D { Scene, PixelFishing, PixelFishingWorld, PixelFishingHtml };
    static constexpr const wchar_t* EXPORTED_PROJECT=L"CrowGame.dxproject";

    std::filesystem::path file,scene=Config::Editor::PROJECT_SCENE;
    std::wstring name=Config::GAME_TITLE;
    int seed=42,startStair=1;
    float hour=12;
    bool load(const std::filesystem::path& path);
    bool save(const std::filesystem::path& path, bool replace=true);
    Kind kind() const { return kind_; }
    void setKind(Kind kind) { kind_=kind; explicitKind_=true; }
    std::filesystem::path root() const { return file.parent_path(); }
    std::filesystem::path sceneFile() const { return root()/scene; }
    int sceneCount() const { return 1+static_cast<int>(otherScenes_.size()); }
    const std::filesystem::path& scenePath(int index) const { return index==0?scene:otherScenes_.at(index-1); }
    std::filesystem::path sceneFile(int index) const;
    std::wstring_view sceneLabel(int index) const;
    bool addScene(const std::filesystem::path& relative);
    Runtime2D runtime2D() const { return runtime2D_; }
    const std::vector<std::filesystem::path>& runtimeFiles() const { return runtimeFiles_; }
    const wchar_t* error() const { return error_; }
    static bool relativePath(const std::filesystem::path& path);
    static bool writeFileAtomically(const std::filesystem::path& path, std::string_view bytes, bool replace);
    static bool validAssetName(std::wstring_view name);
private:
    Kind kind_=Kind::ThreeD;
    Runtime2D runtime2D_=Runtime2D::Scene;
    bool explicitKind_=false;
    std::vector<std::filesystem::path> otherScenes_;
    std::vector<std::filesystem::path> runtimeFiles_;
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

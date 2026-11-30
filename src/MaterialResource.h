#pragma once
#include <array>
#include <filesystem>
#include <string>
#include "Config.h"
#include "Player.h"

// Dữ liệu độc lập renderer để editor và runtime cùng đọc một tài nguyên.
class MaterialResource
{
public:
    struct Surface
    {
        int shader=0,alphaMode=0;
        float alphaCutoff=Config::Editor::ALPHA_CUTOFF_DEFAULT,opacity=Config::Editor::OPACITY_DEFAULT;
        Vec3 tint{1,1,1};
        float emission=0,effect=1,speed=1;
        std::array<wchar_t,Config::Editor::PATH_LENGTH> texture{};
        std::array<float,4> uv{{1,1,0,0}};
        bool custom() const { return opacity!=Config::Editor::OPACITY_DEFAULT || alphaMode!=0 || alphaCutoff!=Config::Editor::ALPHA_CUTOFF_DEFAULT || shader!=0 || tint.x!=1 || tint.y!=1 || tint.z!=1 || emission!=0 || effect!=1 || speed!=1 || texture[0]!=0 || uv!=std::array<float,4>{{1,1,0,0}}; }
    };
    static bool equal(const Surface& a,const Surface& b);
    static bool extension(const std::filesystem::path& path);
    static std::filesystem::path projectFile(const std::filesystem::path& root,const std::filesystem::path& relative);
    static bool valid(const Surface& surface,const std::filesystem::path& root);
    static bool contents(const std::filesystem::path& file,std::string& result);
    static bool load(const std::filesystem::path& file,const std::filesystem::path& root,Surface& surface,std::string& stamp);
    static bool save(const std::filesystem::path& file,const std::filesystem::path& root,const Surface& surface,const std::string* expected,std::string& stamp);
};

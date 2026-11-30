#pragma once
#include <filesystem>
#include <iosfwd>
#include <string>
class SceneEditor;

// Tệp cây con dùng dữ liệu cảnh đã kiểm tra, không lưu model/ảnh trùng trong tệp.
class PrefabResource
{
public:
    static bool extension(const std::filesystem::path& path);
    static bool load(const std::filesystem::path& file,const std::filesystem::path& root,SceneEditor& scene,std::string* stamp=nullptr);
    static bool save(const std::filesystem::path& file,const SceneEditor& scene,const std::string* expected=nullptr,std::string* stamp=nullptr);
    static bool decode(const std::string& bytes,const std::filesystem::path& root,SceneEditor& scene,bool resolveMaterials=false);
    static std::string encode(const SceneEditor& scene);
    static bool contents(const std::filesystem::path& file,std::string& bytes);
    static std::string fingerprint(const std::string& bytes);
private:
    static bool readData(std::istream& in,const std::filesystem::path& root,SceneEditor& scene,bool resolveMaterials);
};

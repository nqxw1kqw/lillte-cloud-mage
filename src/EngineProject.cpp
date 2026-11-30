#include "EngineProject.h"
#include "MaterialResource.h"
#include "PrefabResource.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <windows.h>

bool EngineProject::relativePath(const std::filesystem::path& path)
{
    if(path.empty() || path.is_absolute() || path.has_root_name())return false;
    for(const auto& part:path)if(part==L"..")return false;
    return true;
}

bool EngineProject::load(const std::filesystem::path& path)
{
    try
    {
        std::ifstream in(path);in.imbue(std::locale::classic());
        std::string magic,title,sceneName,extra;int version=0;EngineProject next;
        if(!(in>>magic>>version>>std::quoted(title)>>std::quoted(sceneName)>>next.seed>>next.startStair>>next.hour) ||
            magic!="AIKA_DXLIB_PROJECT" || version!=1 || title.empty() || title.size()>256 ||
            next.seed<1 || next.seed>Config::DEV_MAX_SEED || next.startStair<1 || next.startStair>Config::STAIR_COUNT ||
            !std::isfinite(next.hour) || next.hour<0 || next.hour>=24 || (in>>extra))
            {error_=L"Tệp dự án không hợp lệ";return false;}
        next.scene=std::filesystem::u8path(sceneName);
        if(!relativePath(next.scene)) {error_=L"Đường dẫn cảnh phải nằm trong dự án";return false;}
        next.file=std::filesystem::absolute(path).lexically_normal();next.name=std::filesystem::u8path(title).wstring();
        *this=std::move(next);return true;
    }
    catch(const std::exception&) {error_=L"Không đọc được dự án";return false;}
}

bool EngineProject::save(const std::filesystem::path& path)
{
    try
    {
        if(!relativePath(scene))return false;
        const auto absolute=std::filesystem::absolute(path).lexically_normal();std::filesystem::create_directories(absolute.parent_path());
        auto temporary=absolute;temporary+=L".tmp";
        std::ofstream out(temporary);out.imbue(std::locale::classic());
        out<<"AIKA_DXLIB_PROJECT 1\n"<<std::quoted(std::filesystem::path(name).u8string())<<'\n'<<std::quoted(scene.generic_u8string())<<'\n'
            <<seed<<' '<<startStair<<' '<<std::setprecision(9)<<hour<<'\n';
        out.flush();const bool ok=out.good();out.close();
        if(!ok || out.fail() || !MoveFileExW(temporary.c_str(),absolute.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            {error_=L"Không ghi được tệp dự án";return false;}
        file=absolute;return true;
    }
    catch(const std::exception&) {error_=L"Không lưu được dự án";return false;}
}

bool AssetLibrary::imageExtension(const std::filesystem::path& path)
{
    auto ext=path.extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),towlower);
    return ext==L".png" || ext==L".jpg" || ext==L".jpeg" || ext==L".bmp";
}

bool AssetLibrary::scan(const std::filesystem::path& root)
{
    count_=0;textureCount_=0;materialCount_=0;prefabCount_=0;
    try
    {
        const auto directory=root/L"assets";
        if(!std::filesystem::exists(directory))return true;
        for(const auto& entry:std::filesystem::recursive_directory_iterator(directory,std::filesystem::directory_options::skip_permission_denied))
        {
            if(entry.is_symlink() || !entry.is_regular_file())continue;
            auto extension=entry.path().extension().wstring();std::transform(extension.begin(),extension.end(),extension.begin(),towlower);
            const auto relative=std::filesystem::relative(entry.path(),root);
            if(PrefabResource::extension(entry.path()))
            {
                if(prefabCount_<Config::Editor::MAX_ASSETS) {auto& asset=prefabs_[prefabCount_++];asset.relative=relative;asset.label=entry.path().filename().wstring();}continue;
            }
            if(MaterialResource::extension(entry.path()))
            {
                if(materialCount_<Config::Editor::MAX_ASSETS) {auto& asset=materials_[materialCount_++];asset.relative=relative;asset.label=entry.path().filename().wstring();}
                continue;
            }
            if(imageExtension(entry.path()))
            {
                if(textureCount_<Config::Editor::MAX_ASSETS)
                {
                    auto& asset=textures_[static_cast<size_t>(textureCount_++)];asset.relative=relative;asset.label=entry.path().filename().wstring();
                }
                continue;
            }
            if(relative.begin()==relative.end() || *relative.begin()!=L"assets")continue;
            auto part=relative.begin();++part;if(part==relative.end() || *part!=L"models")continue;
            if(entry.path().parent_path().parent_path().filename()==L"imported" && entry.path().filename().wstring().rfind(L"source-",0)==0)continue;
            if(extension!=L".x" && extension!=L".mv1" && extension!=L".mqo" && extension!=L".pmd" && extension!=L".pmx")continue;
            if(count_>=Config::Editor::MAX_ASSETS)continue;
            auto& asset=assets_[static_cast<size_t>(count_++)];asset.relative=relative;asset.label=entry.path().filename().wstring();
        }
        auto compare=[](const Asset& a,const Asset& b){return a.relative<b.relative;};
        std::sort(assets_.begin(),assets_.begin()+count_,compare);std::sort(textures_.begin(),textures_.begin()+textureCount_,compare);std::sort(materials_.begin(),materials_.begin()+materialCount_,compare);std::sort(prefabs_.begin(),prefabs_.begin()+prefabCount_,compare);
        return true;
    }
    catch(const std::exception&) {return false;}
}

#include "MaterialResource.h"
#include "EngineProject.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <windows.h>

bool MaterialResource::equal(const Surface& a,const Surface& b)
{
    return a.opacity==b.opacity && a.alphaMode==b.alphaMode && a.alphaCutoff==b.alphaCutoff && a.shader==b.shader && a.tint.x==b.tint.x && a.tint.y==b.tint.y && a.tint.z==b.tint.z && a.emission==b.emission && a.effect==b.effect && a.speed==b.speed && std::wcsncmp(a.texture.data(),b.texture.data(),a.texture.size())==0 && a.uv==b.uv;
}

bool MaterialResource::extension(const std::filesystem::path& path)
{
    auto ext=path.extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),towlower);return ext==L".crowmat";
}

std::filesystem::path MaterialResource::projectFile(const std::filesystem::path& root,const std::filesystem::path& relative)
{
    if(!EngineProject::relativePath(relative))return {};
    std::error_code error;const auto base=std::filesystem::weakly_canonical(root,error);if(error)return {};
    const auto result=std::filesystem::weakly_canonical(base/relative,error);if(error)return {};
    auto r=base.begin(),p=result.begin();
    for(;r!=base.end();++r,++p)if(p==result.end() || _wcsicmp(r->c_str(),p->c_str())!=0)return {};
    return result;
}

bool MaterialResource::valid(const Surface& s,const std::filesystem::path& root)
{
    auto range=[](float value,float low,float high){return std::isfinite(value) && value>=low && value<=high;};
    if((s.alphaMode<0 || s.alphaMode>2) || !range(s.opacity,0,1) || !range(s.alphaCutoff,0,1) || (s.shader!=0 && s.shader!=1) || !range(s.tint.x,0,1) || !range(s.tint.y,0,1) || !range(s.tint.z,0,1) || !range(s.emission,0,Config::Editor::MAX_EMISSION) || !range(s.effect,0,Config::Editor::MAX_SURFACE_EFFECT) || !range(s.speed,0,Config::Editor::MAX_SURFACE_EFFECT))return false;
    for(int i=0;i<4;++i)if(!range(s.uv[i],i<2?Config::Editor::MIN_UV_TILE:-Config::Editor::MAX_UV_OFFSET,i<2?Config::Editor::MAX_UV_TILE:Config::Editor::MAX_UV_OFFSET))return false;
    const auto end=std::find(s.texture.begin(),s.texture.end(),L'\0');if(end==s.texture.end())return false;
    if(s.texture[0]) {const std::filesystem::path path(s.texture.data());if(!AssetLibrary::imageExtension(path) || projectFile(root,path).empty())return false;}
    return true;
}

bool MaterialResource::contents(const std::filesystem::path& file,std::string& result)
{
    std::error_code error;const auto size=std::filesystem::file_size(file,error);
    if(error || size>Config::Editor::MAX_MATERIAL_BYTES)return false;
    std::ifstream in(file,std::ios::binary);if(!in)return false;
    result.assign(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());return !in.bad();
}

bool MaterialResource::load(const std::filesystem::path& file,const std::filesystem::path& root,Surface& surface,std::string& stamp)
{
    try
    {
        std::string bytes;if(!extension(file) || !contents(file,bytes))return false;
        std::istringstream in(bytes.rfind("\xef\xbb\xbf",0)==0?bytes.substr(3):bytes);in.imbue(std::locale::classic());std::string magic,texture,extra;int version=0;Surface next;
        if(!(in>>magic>>version>>next.shader>>next.tint.x>>next.tint.y>>next.tint.z>>next.emission>>next.effect>>next.speed>>std::quoted(texture)>>next.uv[0]>>next.uv[1]>>next.uv[2]>>next.uv[3]) || magic!="CROW_MATERIAL" || version<1 || version>Config::Editor::MATERIAL_FORMAT_VERSION)return false;
        if(version>=2 && !(in>>next.alphaMode>>next.alphaCutoff))return false;
        if(version>=3 && !(in>>next.opacity))return false;
        if((version<3 && next.alphaMode>1) || (in>>extra))return false;
        const auto path=std::filesystem::u8path(texture).generic_wstring();if(path.size()>=next.texture.size())return false;
        wcscpy_s(next.texture.data(),next.texture.size(),path.c_str());if(!valid(next,root))return false;
        surface=next;stamp=std::move(bytes);return true;
    }
    catch(const std::exception&) {return false;}
}

bool MaterialResource::save(const std::filesystem::path& file,const std::filesystem::path& root,const Surface& s,const std::string* expected,std::string& stamp)
{
    try
    {
        if(!extension(file) || !valid(s,root))return false;
        std::string current;
        if(expected) {if(!contents(file,current) || current!=*expected)return false;}
        else if(std::filesystem::exists(file))return false;
        std::ostringstream text;text.imbue(std::locale::classic());text<<"CROW_MATERIAL "<<Config::Editor::MATERIAL_FORMAT_VERSION<<'\n'<<std::setprecision(9)
            <<s.shader<<' '<<s.tint.x<<' '<<s.tint.y<<' '<<s.tint.z<<' '<<s.emission<<' '<<s.effect<<' '<<s.speed<<'\n'
            <<std::quoted(std::filesystem::path(s.texture.data()).generic_u8string())<<' '<<s.uv[0]<<' '<<s.uv[1]<<' '<<s.uv[2]<<' '<<s.uv[3]<<'\n'<<s.alphaMode<<' '<<s.alphaCutoff<<' '<<s.opacity<<'\n';
        const auto bytes=text.str();std::filesystem::create_directories(file.parent_path());auto temporary=file;temporary+=L".tmp";
        std::ofstream out(temporary,std::ios::binary|std::ios::trunc);out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));out.flush();const bool good=out.good();out.close();
        if(!good || out.fail())return false;
        // Kiểm tra lại ngay trước khi thay tệp để không ghi đè bản sửa bên ngoài editor.
        if(expected) {if(!contents(file,current) || current!=*expected)return false;}
        const DWORD flags=MOVEFILE_WRITE_THROUGH|(expected?MOVEFILE_REPLACE_EXISTING:0);
        if(!MoveFileExW(temporary.c_str(),file.c_str(),flags))return false;
        stamp=bytes;return true;
    }
    catch(const std::exception&) {return false;}
}

#include "EngineProject.h"
#include "MaterialResource.h"
#include "PrefabResource.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <windows.h>

bool EngineProject::relativePath(const std::filesystem::path& path)
{
    if(path.empty() || path.has_root_path() || path.native().find(L':')!=std::wstring::npos ||
        path.native().find(L'\0')!=std::wstring::npos)return false;
    for(const auto& part:path)if(part==L"..")return false;
    return true;
}

std::filesystem::path EngineProject::sceneFile(int index) const
{
    if(index<0 || index>=sceneCount())return {};
    std::error_code error;
    const auto base=std::filesystem::weakly_canonical(root(),error);
    if(error)return {};
    const auto resolved=std::filesystem::weakly_canonical(base/scenePath(index),error);
    const auto relative=resolved.lexically_relative(base);
    if(error || relative==L"." || !relativePath(relative))return {};
    return resolved;
}

std::wstring_view EngineProject::sceneLabel(int index) const
{
    const std::wstring_view path=scenePath(index).native();
    const auto slash=path.find_last_of(L"/\\");
    const auto filename=slash==path.npos?path:path.substr(slash+1);
    const auto extension=filename.find_last_of(L'.');
    return filename.substr(0,extension==0?filename.size():extension);
}

bool EngineProject::addScene(const std::filesystem::path& relative)
{
    const auto* extension=kind_==Kind::TwoD?L".scene2d":L".scene";
    if(sceneCount()>=Config::Editor::MAX_PROJECT_SCENES || !relativePath(relative) ||
        relative.native().size()>=Config::Editor::PATH_LENGTH || _wcsicmp(relative.extension().c_str(),extension)!=0 ||
        relative.native().find(L':')!=std::wstring::npos)return false;
    const auto normalized=relative.lexically_normal();
    for(int i=0;i<sceneCount();++i)
        if(_wcsicmp(scenePath(i).lexically_normal().c_str(),normalized.c_str())==0)return false;
    otherScenes_.push_back(normalized);
    if(!file.empty())
    {
        const auto added=sceneFile(sceneCount()-1);
        bool unique=!added.empty();
        for(int i=0;unique && i<sceneCount()-1;++i)
            unique=_wcsicmp(added.c_str(),sceneFile(i).c_str())!=0;
        if(!unique){otherScenes_.pop_back();return false;}
    }
    return true;
}

bool EngineProject::load(const std::filesystem::path& path)
{
    try
    {
        std::ifstream in(path);in.imbue(std::locale::classic());
        std::string magic,title,sceneName,extra;int version=0;EngineProject next;
        error_=L"Tệp dự án không hợp lệ";
        if(!(in>>magic>>version) || magic!="AIKA_DXLIB_PROJECT" || version<1 || version>4)return false;
        if(version>=3)
        {
            std::string kind;
            if(!(in>>kind) || (kind!="2D" && kind!="3D"))return false;
            next.setKind(kind=="2D"?Kind::TwoD:Kind::ThreeD);
        }
        if(!(in>>std::quoted(title)>>std::quoted(sceneName)) || title.empty() || title.size()>256)return false;
        if(next.kind_==Kind::ThreeD &&
            (!(in>>next.seed>>next.startStair>>next.hour) || next.seed<1 || next.seed>Config::DEV_MAX_SEED ||
             next.startStair<1 || next.startStair>Config::STAIR_COUNT || !std::isfinite(next.hour) ||
             next.hour<0 || next.hour>=24))return false;
        next.scene=std::filesystem::u8path(sceneName);
        if(!relativePath(next.scene)) {error_=L"Đường dẫn cảnh phải nằm trong dự án";return false;}
        next.file=std::filesystem::absolute(path).lexically_normal();next.name=std::filesystem::u8path(title).wstring();
        if(next.kind_==Kind::TwoD &&
            (_wcsicmp(next.scene.extension().c_str(),L".scene2d")!=0 || next.sceneFile(0).empty()))return false;
        if(version>=2)
        {
            int count=0;
            if(!(in>>count) || count<(version==2?1:0) || count>=Config::Editor::MAX_PROJECT_SCENES ||
               next.sceneFile(0).empty())
                {error_=L"Danh sách cảnh dự án không hợp lệ";return false;}
            for(int i=0;i<count;++i)
            {
                if(!(in>>std::quoted(sceneName)) || !next.addScene(std::filesystem::u8path(sceneName)))
                    {error_=L"Danh sách cảnh dự án không hợp lệ";return false;}
            }
        }
        if(version==4)
        {
            error_=L"Cấu hình chạy dự án 2D không hợp lệ";
            std::string runtime;
            int count=0;
            if(next.kind_!=Kind::TwoD || !(in>>runtime>>count) || (runtime!="pixel-fishing" && runtime!="pixel-fishing-world" && runtime!="pixel-fishing-html") ||
               count<1 || count>Config::Editor::MAX_ASSETS)return false;
            if(runtime=="pixel-fishing-html")next.runtime2D_=Runtime2D::PixelFishingHtml;
            else if(runtime=="pixel-fishing-world")next.runtime2D_=Runtime2D::PixelFishingWorld;
            else next.runtime2D_=Runtime2D::PixelFishing;
            for(int i=0;i<count;++i)
            {
                if(!(in>>std::quoted(extra)) || extra.size()>Config::Editor::PATH_LENGTH*4)return false;
                auto asset=std::filesystem::u8path(extra);
                if(!relativePath(asset) || *asset.begin()!=L"assets" ||
                   (!AssetLibrary::imageExtension(asset) && _wcsicmp(asset.extension().c_str(),L".wav")!=0))
                    return false;
                asset=asset.lexically_normal().make_preferred();
                if(std::any_of(next.runtimeFiles_.begin(),next.runtimeFiles_.end(),[&](const auto& existing){
                    return _wcsicmp(existing.c_str(),asset.c_str())==0;
                }))return false;
                next.runtimeFiles_.push_back(std::move(asset));
            }
        }
        if(in>>extra){error_=L"Tệp dự án không hợp lệ";return false;}
        *this=std::move(next);return true;
    }
    catch(const std::exception&) {error_=L"Không đọc được dự án";return false;}
}

bool EngineProject::validAssetName(std::wstring_view name)
{
    if(name.empty() || name.size()>=Config::Editor::NAME_LENGTH || name.back()==L'.' || name.back()==L' ' ||
       name.find_first_of(L"<>:\"/\\|?*")!=name.npos ||
       std::any_of(name.begin(),name.end(),[](wchar_t ch){return ch<L' ';}))return false;

    auto stem=name.substr(0,name.find(L'.'));
    while(!stem.empty() && stem.back()==L' ')stem.remove_suffix(1);
    const std::wstring base(stem);
    for(const auto* reserved:{L"CON",L"PRN",L"AUX",L"NUL",L"CONIN$",L"CONOUT$"})
        if(_wcsicmp(base.c_str(),reserved)==0)return false;
    if(base.size()!=4 || std::wstring_view(L"123456789¹²³").find(base.back())==name.npos)return true;
    return _wcsnicmp(base.c_str(),L"COM",3)!=0 && _wcsnicmp(base.c_str(),L"LPT",3)!=0;
}

bool EngineProject::writeFileAtomically(const std::filesystem::path& path, std::string_view bytes, bool replace)
{
    if(path.empty() || bytes.size()>MAXDWORD)return false;
    std::error_code error;
    if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path(),error);
    if(error)return false;

    // Tên tạm theo tiến trình và luồng để hai editor cùng lưu không dùng chung tệp.
    auto temporary=path;
    temporary+=L".tmp."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetCurrentThreadId())+
        L"."+std::to_wstring(GetTickCount64());
    const HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    const DWORD count=static_cast<DWORD>(bytes.size());
    DWORD written=0;
    const bool complete=WriteFile(file,bytes.data(),count,&written,nullptr) && written==count && FlushFileBuffers(file);
    const bool closed=CloseHandle(file)!=FALSE;
    const DWORD flags=MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0);
    if(complete && closed && MoveFileExW(temporary.c_str(),path.c_str(),flags))return true;
    DeleteFileW(temporary.c_str());
    return false;
}

bool EngineProject::save(const std::filesystem::path& path, bool replace)
{
    try
    {
        error_=L"Không ghi được tệp dự án";
        const auto title=std::filesystem::path(name).u8string();
        if(title.empty() || title.size()>256 || !relativePath(scene) || (kind_==Kind::TwoD &&
            _wcsicmp(scene.extension().c_str(),L".scene2d")!=0))return false;
        const auto absolute=std::filesystem::absolute(path).lexically_normal();
        const bool customRuntime=runtime2D_!=Runtime2D::Scene;
        if(customRuntime && kind_!=Kind::TwoD)return false;
        const int version=customRuntime?4:explicitKind_?3:otherScenes_.empty()?1:2;
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<"AIKA_DXLIB_PROJECT "<<version<<'\n';
        if(version>=3)out<<(kind_==Kind::TwoD?"2D":"3D")<<'\n';
        out<<std::quoted(title)<<'\n'<<std::quoted(scene.generic_u8string())<<'\n';
        if(kind_==Kind::ThreeD)out<<seed<<' '<<startStair<<' '<<std::setprecision(9)<<hour<<'\n';
        if(version>=2)
        {
            out<<otherScenes_.size()<<'\n';
            for(const auto& entry:otherScenes_)out<<std::quoted(entry.generic_u8string())<<'\n';
        }
        if(customRuntime)
        {
            const auto* runtime=runtime2D_==Runtime2D::PixelFishingHtml?"pixel-fishing-html":
                runtime2D_==Runtime2D::PixelFishingWorld?"pixel-fishing-world":"pixel-fishing";
            out<<runtime<<' '<<runtimeFiles_.size()<<'\n';
            for(const auto& asset:runtimeFiles_)out<<std::quoted(asset.generic_u8string())<<'\n';
        }
        if(!out || !writeFileAtomically(absolute,out.str(),replace))return false;
        file=absolute;error_=L"";return true;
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

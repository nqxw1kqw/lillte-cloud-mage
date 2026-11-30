#include "PrefabResource.h"
#include "SceneEditor.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <vector>
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")

bool PrefabResource::extension(const std::filesystem::path& path)
{
    auto ext=path.extension().wstring();std::transform(ext.begin(),ext.end(),ext.begin(),towlower);return ext==L".crowprefab";
}

std::string PrefabResource::fingerprint(const std::string& bytes)
{
    struct Guard {BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;std::vector<unsigned char> object;~Guard(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}} guard;
    DWORD length=0,read=0;
    if(BCryptOpenAlgorithmProvider(&guard.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0 || BCryptGetProperty(guard.algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&length),sizeof(length),&read,0)<0)return {};
    guard.object.resize(length);std::array<unsigned char,32> digest{};
    if(BCryptCreateHash(guard.algorithm,&guard.hash,guard.object.data(),length,nullptr,0,0)<0 || BCryptHashData(guard.hash,reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),static_cast<ULONG>(bytes.size()),0)<0 || BCryptFinishHash(guard.hash,digest.data(),static_cast<ULONG>(digest.size()),0)<0)return {};
    std::string result;result.reserve(64);constexpr char hex[]="0123456789abcdef";for(auto value:digest){result+=hex[value>>4];result+=hex[value&15];}return result;
}

bool PrefabResource::contents(const std::filesystem::path& file,std::string& bytes)
{
    std::error_code error;const auto size=std::filesystem::file_size(file,error);
    if(!extension(file) || error || size>Config::Editor::MAX_PREFAB_BYTES)return false;
    std::ifstream in(file,std::ios::binary);std::string data(static_cast<size_t>(size),'\0');in.read(data.data(),static_cast<std::streamsize>(data.size()));
    if(static_cast<size_t>(in.gcount())!=data.size() || in.peek()!=std::char_traits<char>::eof())return false;
    bytes=std::move(data);return true;
}

bool PrefabResource::readData(std::istream& in,const std::filesystem::path& root,SceneEditor& scene,bool resolveMaterials)
{
    if(in.peek()==0xef){char bom[3]{};in.read(bom,3);if(std::string(bom,3)!="\xef\xbb\xbf")return false;}
    std::string magic;int version=0;std::uint64_t next=1;
    if(!(in>>magic>>version) || magic!="CROW_PREFAB" || version<1 || version>Config::Editor::PREFAB_FORMAT_VERSION)return false;
    if(version>=2 && (!(in>>next) || next<2 || next>Config::Editor::PREFAB_ID_MAX))return false;
    scene.setAssetRoot(root);
    if(!scene.readData(in,resolveMaterials,false) || !scene.worldScene() || scene.count()==0 || !scene.prefabs_.empty() || scene.at(0).parent!=-1 || scene.at(0).offset.x!=0 || scene.at(0).offset.y!=0 || scene.at(0).offset.z!=0)return false;
    for(int i=0;i<scene.count();++i)
    {
        auto& object=scene.objects_[i];if(object.prefabInstance || (i>0 && object.parent<0))return false;
        if(version==1)object.prefabNode=static_cast<std::uint64_t>(i)+1;
        if(!object.prefabNode || (version>=2 && object.prefabNode>=next))return false;
        for(int j=0;j<i;++j)if(scene.at(j).prefabNode==object.prefabNode)return false;
    }
    scene.prefabVersion_=version;scene.prefabNextNode_=version==1?static_cast<std::uint64_t>(scene.count())+1:next;return true;
}

bool PrefabResource::decode(const std::string& bytes,const std::filesystem::path& root,SceneEditor& scene,bool resolveMaterials)
{
    try {if(bytes.size()>Config::Editor::MAX_PREFAB_BYTES)return false;std::istringstream in(bytes);auto next=std::make_unique<SceneEditor>();if(!readData(in,root,*next,resolveMaterials))return false;scene=std::move(*next);return true;}catch(const std::exception&){return false;}
}

std::string PrefabResource::encode(const SceneEditor& scene)
{
    std::ostringstream out;out<<"CROW_PREFAB "<<Config::Editor::PREFAB_FORMAT_VERSION<<' '<<scene.prefabNextNode_<<'\n';scene.writeData(out);return out.str();
}

bool PrefabResource::load(const std::filesystem::path& file,const std::filesystem::path& root,SceneEditor& scene,std::string* stamp)
{
    try {std::string bytes;if(!contents(file,bytes))return false;const auto hash=stamp?fingerprint(bytes):std::string{};if(stamp && hash.empty())return false;if(!decode(bytes,root,scene,true))return false;if(stamp)*stamp=hash;return true;}catch(const std::exception&){return false;}
}

bool PrefabResource::save(const std::filesystem::path& file,const SceneEditor& scene,const std::string* expected,std::string* stamp)
{
    HANDLE handle=INVALID_HANDLE_VALUE;std::filesystem::path temporary;
    try
    {
        std::string previous;
        auto unchanged=[&](){return expected?contents(file,previous) && fingerprint(previous)==*expected:!std::filesystem::exists(file);};
        if(!extension(file) || !scene.worldScene() || scene.count()==0 || !unchanged())return false;
        const auto bytes=encode(scene);auto checked=std::make_unique<SceneEditor>();
        if(!decode(bytes,scene.assetRoot_,*checked))return false;
        std::filesystem::create_directories(file.parent_path());temporary=file;temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
        handle=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(handle==INVALID_HANDLE_VALUE)return false;
        DWORD written=0;const bool good=WriteFile(handle,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr) && written==bytes.size() && FlushFileBuffers(handle);
        const bool closed=CloseHandle(handle)!=FALSE;handle=INVALID_HANDLE_VALUE;
        if(!good || !closed || !unchanged() || !MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_WRITE_THROUGH|(expected?MOVEFILE_REPLACE_EXISTING:0))){DeleteFileW(temporary.c_str());return false;}
        if(stamp)*stamp=fingerprint(bytes);return !stamp || !stamp->empty();
    }
    catch(const std::exception&){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);if(!temporary.empty())DeleteFileW(temporary.c_str());return false;}
}

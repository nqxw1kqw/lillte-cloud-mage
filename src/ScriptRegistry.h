#pragma once
#include "Script.h"
#include <array>
#include <memory>

// Đăng ký tường minh, không dùng biến toàn cục hoặc tự nạp DLL lạ từ dự án.
class ScriptRegistry
{
public:
    using Factory=std::unique_ptr<Script>(*)();
    struct Entry {const wchar_t* name=nullptr;Factory create=nullptr;Vec3 values{};float rate=Config::Editor::DEFAULT_SCRIPT_RATE;const wchar_t* source=L"src/ProjectScripts.cpp";};
    ScriptRegistry();
    template<class T> bool add(const wchar_t* name,Vec3 values={},float rate=Config::Editor::DEFAULT_SCRIPT_RATE,const wchar_t* source=L"src/ProjectScripts.cpp")
    {
        return addFactory(name,[]()->std::unique_ptr<Script> {return std::make_unique<T>();},values,rate,source);
    }
    bool addFactory(const wchar_t* name,Factory factory,Vec3 values,float rate,const wchar_t* source=L"src/ProjectScripts.cpp");
    int find(const wchar_t* name) const;
    int count() const { return count_; }
    const Entry& at(int index) const { return entries_[static_cast<size_t>(index)]; }
private:
    std::array<Entry,Config::Editor::MAX_SCRIPT_CLASSES> entries_{};
    int count_=0;
};

void registerEngineScripts(ScriptRegistry& registry);

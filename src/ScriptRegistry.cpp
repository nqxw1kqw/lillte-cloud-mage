#include "ScriptRegistry.h"
#include "ProjectScripts.h"
#include <cwchar>
#include <cmath>

ScriptRegistry::ScriptRegistry()
{
    registerEngineScripts(*this);registerProjectScripts(*this);
}

int ScriptRegistry::find(const wchar_t* name) const
{
    if(!name)return -1;
    for(int i=0;i<count_;++i)if(std::wcscmp(name,at(i).name)==0)return i;
    return -1;
}

bool ScriptRegistry::addFactory(const wchar_t* name,Factory factory,Vec3 values,float rate,const wchar_t* source)
{
    if(!name || !name[0] || std::wcslen(name)>=Config::Editor::NAME_LENGTH || !factory || count_>=Config::Editor::MAX_SCRIPT_CLASSES || find(name)>=0)return false;
    if(!std::isfinite(rate) || rate<0 || rate>Config::Editor::MAX_SCRIPT_VALUE || !std::isfinite(values.x) || !std::isfinite(values.y) || !std::isfinite(values.z) ||
        std::abs(values.x)>Config::Editor::MAX_SCRIPT_VALUE || std::abs(values.y)>Config::Editor::MAX_SCRIPT_VALUE || std::abs(values.z)>Config::Editor::MAX_SCRIPT_VALUE)return false;
    entries_[static_cast<size_t>(count_++)]={name,factory,values,rate,source?source:L"src/ProjectScripts.cpp"};return true;
}

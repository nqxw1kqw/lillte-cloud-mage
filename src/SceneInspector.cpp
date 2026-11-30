#include "SceneEditor.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cwchar>
#include <limits>

namespace
{
    template<class Object> auto number(Object& o,int page,int field)->decltype(&o.scale)
    {
        auto axis=[](auto& v,int component){return component==0?&v.x:component==1?&v.y:&v.z;};
        if(page==0){if(field<3)return axis(o.offset,field);if(field==3)return &o.yaw;if(field==4)return &o.scale;if(field==8)return &o.pitch;if(field==9)return &o.roll;}
        if(page==1){if(field>=1 && field<=3)return axis(o.collider.half,field-1);if(field>=4 && field<=6)return axis(o.collider.center,field-4);}
        if(page==2){if(field==1)return &o.light.power;if(field==2)return &o.light.range;if(field>=3 && field<=5)return axis(o.light.color,field-3);if(field>=6 && field<=8)return axis(o.light.center,field-6);}
        if(page==3){if(SceneEditor::tunable(o.type))return field<3?axis(o.gameplayFactors,field):&o.gameplayRate;if(field>=2 && field<=4)return axis(o.behaviour.values,field-2);if(field==5)return &o.behaviour.rate;}
        if(page==4){if(field>=1 && field<=3)return axis(o.surface.tint,field-1);if(field==4)return &o.surface.emission;if(field==5)return &o.surface.effect;if(field==6)return &o.surface.speed;}
        if(page==5){if(field<4)return &o.surface.uv[field];if(field==5)return &o.surface.alphaCutoff;if(field==6)return &o.surface.opacity;}
        return nullptr;
    }
}

bool SceneEditor::formatNumber(float value,wchar_t* output,size_t capacity)
{
    if(!output || !capacity || !std::isfinite(value))return false;char text[64]{};
    const auto result=std::to_chars(text,text+sizeof(text),value);
    if(result.ec!=std::errc{} || static_cast<size_t>(result.ptr-text)>=capacity)return false;
    size_t i=0;for(const auto* ch=text;ch!=result.ptr;++ch)output[i++]=static_cast<wchar_t>(*ch);output[i]=0;return true;
}

bool SceneEditor::propertyNumber(int page,int field,float& value) const
{
    if(selected_<0 || page<0 || page>=6 || field<0 || field>=propertyCount(page) || !propertyEditable(page,field))return false;
    const auto& object=at(selected_);
    if(page==0 && (field==5 || field==7)){value=static_cast<float>((field==5?object.anchor:object.parent)+1);return true;}
    const auto* scalar=number(object,page,field);if(!scalar)return false;value=*scalar;return true;
}

bool SceneEditor::propertyNumberRange(int page,int field,float& minimum,float& maximum) const
{
    float current=0;if(!propertyNumber(page,field,current))return false;
    minimum=0;maximum=1;
    if(page==0)
    {
        if(field<3){minimum=-Config::Editor::MAX_OFFSET;maximum=Config::Editor::MAX_OFFSET;}
        else if(field==4){minimum=Config::Editor::MIN_SCALE;maximum=Config::Editor::MAX_SCALE;}
        else if(field==5){minimum=gameplay(at(selected_).type)?1.f:0.f;maximum=static_cast<float>(Config::STAIR_COUNT);}
        else if(field==7){minimum=prefabDocument_?1.f:0.f;maximum=static_cast<float>(count_);}
        else {minimum=-360;maximum=360;}
    }
    else if(page==1){minimum=field<=3?Config::Editor::MIN_COLLIDER_HALF:-Config::Editor::MAX_OFFSET;maximum=field<=3?Config::Editor::MAX_COLLIDER_HALF:Config::Editor::MAX_OFFSET;}
    else if(page==2){if(field==1)maximum=Config::Editor::MAX_LIGHT_POWER;else if(field==2){minimum=1;maximum=Config::Editor::MAX_LIGHT_RANGE;}else if(field>=6){minimum=-Config::Editor::MAX_OFFSET;maximum=Config::Editor::MAX_OFFSET;}}
    else if(page==3){if(tunable(at(selected_).type)){minimum=Config::Editor::MIN_GAME_FACTOR;maximum=Config::Editor::MAX_GAME_FACTOR;}else{minimum=field==5?0.f:-Config::Editor::MAX_SCRIPT_VALUE;maximum=Config::Editor::MAX_SCRIPT_VALUE;}}
    else if(page==4){if(field==4)maximum=Config::Editor::MAX_EMISSION;else if(field>4)maximum=Config::Editor::MAX_SURFACE_EFFECT;}
    else if(page==5 && field<4){minimum=field<2?Config::Editor::MIN_UV_TILE:-Config::Editor::MAX_UV_OFFSET;maximum=field<2?Config::Editor::MAX_UV_TILE:Config::Editor::MAX_UV_OFFSET;}
    return true;
}

bool SceneEditor::setPropertyNumber(int page,int field,double value)
{
    float minimum=0,maximum=0;
    if(!propertyNumberRange(page,field,minimum,maximum)){feedback_=L"Trường này không nhận số hoặc đang bị khóa";return false;}
    if(!std::isfinite(value) || std::abs(value)>std::numeric_limits<float>::max()){feedback_=L"Hãy nhập một số hữu hạn hợp lệ";return false;}
    const float converted=static_cast<float>(value);
    if(converted<minimum || converted>maximum){feedback_=L"Giá trị nằm ngoài giới hạn cho phép";return false;}
    const bool integer=page==0 && (field==5 || field==7);
    if(integer && std::floor(value)!=value){feedback_=L"Neo bậc và số thứ tự cha phải là số nguyên";return false;}
    if(page==0 && field==7)
    {
        const int parent=static_cast<int>(value)-1;
        if(parent==selected_ || (!worldScene_ && parent>=0 && at(parent).type!=Type::Group)){feedback_=L"Cha không hợp lệ · Chọn nhóm hoặc gốc cảnh";return false;}
        int ancestor=parent;
        for(int depth=0;ancestor>=0;++depth){if(ancestor==selected_ || depth>Config::Editor::MAX_NODE_DEPTH){feedback_=L"Không thể tạo vòng lặp cha/con";return false;}ancestor=at(ancestor).parent;}
    }
    finishDrag();auto& object=objects_[selected_];const Object previous=object;
    if(integer){auto& target=field==5?object.anchor:object.parent;const int next=static_cast<int>(value)-1;if(target==next)return true;target=next;}
    else {auto* target=number(object,page,field);if(*target==converted)return true;*target=converted;}
    for(int i=0;i<count_;++i)
    {
        const float scale=worldScale(at(i));
        if(depth(i)>Config::Editor::MAX_NODE_DEPTH || !std::isfinite(scale) || scale<Config::Editor::MIN_WORLD_SCALE || scale>Config::Editor::MAX_WORLD_SCALE){object=previous;feedback_=L"Nhóm quá sâu hoặc tỉ lệ kế thừa vượt giới hạn";return false;}
    }
    if(page==4 || page==5)propagateSurface();
    dirty_=true;reloadArmed_=false;gizmo_={};colliderGizmo_={};remember();feedback_=L"Đã nhập giá trị · Ctrl+Z: hoàn tác";return true;
}

bool SceneEditor::setObjectName(const wchar_t* name)
{
    if(selected_<0 || !name)return false;
    size_t length=0;while(length<Config::Editor::NAME_LENGTH && name[length])++length;
    if(length>=Config::Editor::NAME_LENGTH){feedback_=L"Tên quá dài · Tối đa 63 ký tự UTF-16";return false;}
    size_t first=0;while(first<length && name[first]==L' ')++first;while(length>first && name[length-1]==L' ')--length;
    for(size_t i=first;i<length;++i)
    {
        const unsigned ch=name[i];
        if(ch<32 || (ch>=127 && ch<=159)){feedback_=L"Tên không được chứa xuống dòng hoặc ký tự điều khiển";return false;}
        if(ch>=0xd800 && ch<=0xdbff){if(i+1>=length || name[i+1]<0xdc00 || name[i+1]>0xdfff){feedback_=L"Tên có ký tự Unicode không hợp lệ";return false;}++i;}
        else if(ch>=0xdc00 && ch<=0xdfff){feedback_=L"Tên có ký tự Unicode không hợp lệ";return false;}
    }
    std::array<wchar_t,Config::Editor::NAME_LENGTH> next{};std::copy(name+first,name+length,next.begin());
    finishDrag();if(std::wcscmp(objects_[selected_].name.data(),next.data())==0)return true;
    objects_[selected_].name=next;dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã đổi tên · Ctrl+Z: hoàn tác";return true;
}

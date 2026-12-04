#include "PrefabOverrides.h"
#include <cwchar>

namespace
{
    using Field=PrefabOverrides::Field;
    template<class Object> auto number(Object& object,Field field)->decltype(&object.scale)
    {
        switch(field)
        {
        case Field::PositionX:return &object.offset.x;
        case Field::PositionY:return &object.offset.y;
        case Field::PositionZ:return &object.offset.z;
        case Field::Yaw:return &object.yaw;
        case Field::Pitch:return &object.pitch;
        case Field::Roll:return &object.roll;
        case Field::Scale:return &object.scale;
        case Field::ColliderHalfX:return &object.collider.half.x;
        case Field::ColliderHalfY:return &object.collider.half.y;
        case Field::ColliderHalfZ:return &object.collider.half.z;
        case Field::ColliderCenterX:return &object.collider.center.x;
        case Field::ColliderCenterY:return &object.collider.center.y;
        case Field::ColliderCenterZ:return &object.collider.center.z;
        case Field::LightPower:return &object.light.power;
        case Field::LightRange:return &object.light.range;
        case Field::LightRed:return &object.light.color.x;
        case Field::LightGreen:return &object.light.color.y;
        case Field::LightBlue:return &object.light.color.z;
        case Field::LightCenterX:return &object.light.center.x;
        case Field::LightCenterY:return &object.light.center.y;
        case Field::LightCenterZ:return &object.light.center.z;
        case Field::ScriptX:return &object.behaviour.values.x;
        case Field::ScriptY:return &object.behaviour.values.y;
        case Field::ScriptZ:return &object.behaviour.values.z;
        case Field::ScriptRate:return &object.behaviour.rate;
        case Field::TintRed:return &object.surface.tint.x;
        case Field::TintGreen:return &object.surface.tint.y;
        case Field::TintBlue:return &object.surface.tint.z;
        case Field::Emission:return &object.surface.emission;
        case Field::Effect:return &object.surface.effect;
        case Field::Speed:return &object.surface.speed;
        case Field::TileU:return &object.surface.uv[0];
        case Field::TileV:return &object.surface.uv[1];
        case Field::OffsetU:return &object.surface.uv[2];
        case Field::OffsetV:return &object.surface.uv[3];
        case Field::AlphaCutoff:return &object.surface.alphaCutoff;
        case Field::Opacity:return &object.surface.opacity;
        default:return nullptr;
        }
    }
    template<class Object> auto boolean(Object& object,Field field)->decltype(&object.visible)
    {
        switch(field)
        {
        case Field::Visible:return &object.visible;
        case Field::ColliderEnabled:return &object.collider.enabled;
        case Field::LightEnabled:return &object.light.enabled;
        case Field::ScriptEnabled:return &object.behaviour.enabled;
        default:return nullptr;
        }
    }
    template<class Object> auto integer(Object& object,Field field)->decltype(&object.surface.shader)
    {
        switch(field)
        {
        case Field::Shader:return &object.surface.shader;
        case Field::AlphaMode:return &object.surface.alphaMode;
        case Field::ModelAnimation:return &object.modelAnimation;
        default:return nullptr;
        }
    }
    const wchar_t* text(const SceneEditor::Object& object,Field field)
    {
        switch(field)
        {
        case Field::Name:return object.name.data();
        case Field::ScriptClass:return object.behaviour.className.data();
        case Field::Material:return object.material.data();
        case Field::Texture:return object.surface.texture.data();
        default:return nullptr;
        }
    }
}

bool PrefabOverrides::changed(const SceneEditor::Object& local,const SceneEditor::Object& base,Field field,bool root)
{
    if(field< Field::Visual || field>=Field::PropertyCount)return false;
    if(root && field>=Field::PositionX && field<=Field::PositionZ)return false;
    if(field>=Field::Shader && field<=Field::Opacity && (local.material[0] || base.material[0]))return false;
    if((field==Field::ModelAnimation || field==Field::Animator) &&
        (local.type!=SceneEditor::Type::Model || base.type!=local.type || local.model!=base.model))return false;
    if(field==Field::Animator)return !(local.animator==base.animator);
    if(field==Field::CameraFollow)return local.type==SceneEditor::Type::Camera && base.type==local.type &&
        !(local.cameraFollow==base.cameraFollow);
    if(field==Field::ColliderShape)return !local.collider.sameShape(base.collider);
    if(field==Field::Visual)return local.type!=base.type || std::wcscmp(local.model.data(),base.model.data())!=0;
    if(const auto* value=number(local,field))return *value!=*number(base,field);
    if(const auto* value=boolean(local,field))return *value!=*boolean(base,field);
    if(const auto* value=integer(local,field))return *value!=*integer(base,field);
    if(const auto* value=text(local,field))return field==Field::Texture || field==Field::Material?_wcsicmp(value,text(base,field))!=0:std::wcscmp(value,text(base,field))!=0;
    return false;
}

bool PrefabOverrides::copy(SceneEditor::Object& target,const SceneEditor::Object& source,Field field)
{
    if((field==Field::ModelAnimation || field==Field::Animator) &&
        (target.type!=SceneEditor::Type::Model || target.model!=source.model))return false;
    if(auto* value=number(target,field)){*value=*number(source,field);return true;}
    if(auto* value=boolean(target,field)){*value=*boolean(source,field);return true;}
    if(auto* value=integer(target,field)){*value=*integer(source,field);return true;}
    switch(field)
    {
    case Field::Visual:target.type=source.type;target.model=source.model;target.modelAnimation=source.modelAnimation;
        target.animator=source.animator;target.cameraFollow=source.cameraFollow;return true;
    case Field::Animator:target.animator=source.animator;return true;
    case Field::CameraFollow:
        if(target.type!=SceneEditor::Type::Camera || source.type!=target.type)return false;
        target.cameraFollow=source.cameraFollow;return true;
    case Field::ColliderShape:
        target.collider.kind=source.collider.kind;target.collider.action=source.collider.action;
        target.collider.radius=source.collider.radius;target.collider.height=source.collider.height;return true;
    case Field::Name:target.name=source.name;return true;
    case Field::ScriptClass:target.behaviour.className=source.behaviour.className;return true;
    case Field::Material:target.material=source.material;target.surface=source.surface;return true;
    case Field::Texture:target.surface.texture=source.surface.texture;return true;
    default:return false;
    }
}

int PrefabOverrides::properties(const SceneEditor::Object& local,const SceneEditor::Object& base,bool root,Field* output,int capacity)
{
    int count=0;for(int i=0;i<static_cast<int>(Field::PropertyCount);++i){const auto field=static_cast<Field>(i);if(!changed(local,base,field,root))continue;if(output && count<capacity)output[count]=field;++count;}return count;
}

const wchar_t* PrefabOverrides::label(Field field)
{
    switch(field)
    {
    case Field::Visual:return L"Hình 3D / Model";
    case Field::PositionX:return L"Vị trí X";
    case Field::PositionY:return L"Vị trí Y";
    case Field::PositionZ:return L"Vị trí Z";
    case Field::Yaw:return L"Xoay Y";
    case Field::Pitch:return L"Xoay X";
    case Field::Roll:return L"Xoay Z";
    case Field::Scale:return L"Tỉ lệ";
    case Field::ColliderHalfX:return L"Nửa hộp X";
    case Field::ColliderHalfY:return L"Nửa hộp Y";
    case Field::ColliderHalfZ:return L"Nửa hộp Z";
    case Field::ColliderCenterX:return L"Tâm hộp X";
    case Field::ColliderCenterY:return L"Tâm hộp Y";
    case Field::ColliderCenterZ:return L"Tâm hộp Z";
    case Field::LightPower:return L"Cường độ đèn";
    case Field::LightRange:return L"Phạm vi đèn";
    case Field::LightRed:return L"Đèn · Đỏ";
    case Field::LightGreen:return L"Đèn · Lục";
    case Field::LightBlue:return L"Đèn · Lam";
    case Field::LightCenterX:return L"Tâm đèn X";
    case Field::LightCenterY:return L"Tâm đèn Y";
    case Field::LightCenterZ:return L"Tâm đèn Z";
    case Field::ScriptX:return L"Script · Giá trị X";
    case Field::ScriptY:return L"Script · Giá trị Y";
    case Field::ScriptZ:return L"Script · Giá trị Z";
    case Field::ScriptRate:return L"Script · Tốc độ";
    case Field::TintRed:return L"Màu · Đỏ";
    case Field::TintGreen:return L"Màu · Lục";
    case Field::TintBlue:return L"Màu · Lam";
    case Field::Emission:return L"Phát sáng";
    case Field::Effect:return L"Hệ số hiệu ứng";
    case Field::Speed:return L"Tốc độ hiệu ứng";
    case Field::TileU:return L"Lặp ngang";
    case Field::TileV:return L"Lặp dọc";
    case Field::OffsetU:return L"Dời UV X";
    case Field::OffsetV:return L"Dời UV Y";
    case Field::AlphaCutoff:return L"Ngưỡng cắt";
    case Field::Opacity:return L"Độ đục";
    case Field::Visible:return L"Hiển thị";
    case Field::ColliderEnabled:return L"Bật collider";
    case Field::LightEnabled:return L"Bật đèn";
    case Field::ScriptEnabled:return L"Bật script";
    case Field::Shader:return L"Shader";
    case Field::AlphaMode:return L"Chế độ ảnh";
    case Field::ModelAnimation:return L"Clip hoạt ảnh";
    case Field::Animator:return L"Animator";
    case Field::CameraFollow:return L"Camera bám mục tiêu";
    case Field::ColliderShape:return L"Loại va chạm";
    case Field::Name:return L"Tên đối tượng";
    case Field::ScriptClass:return L"Lớp script";
    case Field::Material:return L"Liên kết vật liệu";
    case Field::Texture:return L"Ảnh màu";
    case Field::Parent:return L"Cha của vật";
    case Field::Added:return L"Vật thêm cục bộ";
    case Field::Removed:return L"Vật đã xóa";
    default:return L"";
    }
}

void PrefabOverrides::valueText(const SceneEditor::Object& object,Field field,wchar_t* output,size_t length,bool precise)
{
    if(!output || length==0)return;output[0]=0;
    if(const auto* value=number(object,field)){swprintf_s(output,length,precise?L"%.9g":L"%.6g",static_cast<double>(*value));return;}
    if(const auto* value=boolean(object,field)){wcscpy_s(output,length,*value?L"Có":L"Không");return;}
    if(field==Field::Shader){wcscpy_s(output,length,object.surface.shader?L"Không đèn":L"Gốc");return;}
    if(field==Field::AlphaMode){wcscpy_s(output,length,object.surface.alphaMode==2?L"Trong suốt":object.surface.alphaMode==1?L"Cắt nền":L"Đặc");return;}
    if(field==Field::ModelAnimation)
    {
        if(object.modelAnimation<0)wcscpy_s(output,length,L"Dừng");
        else swprintf_s(output,length,L"%d",object.modelAnimation+1);
        return;
    }
    if(field==Field::Animator)
    {
        if(object.animator.enabled)swprintf_s(output,length,L"%.2f s",static_cast<double>(object.animator.blend));
        else wcscpy_s(output,length,L"Tắt");
        return;
    }
    if(field==Field::CameraFollow)
    {
        if(object.cameraFollow.enabled)swprintf_s(output,length,L"%.2g / %.2g / %.2g",
            static_cast<double>(object.cameraFollow.distance),static_cast<double>(object.cameraFollow.height),
            static_cast<double>(object.cameraFollow.rate));
        else wcscpy_s(output,length,L"Cố định");
        return;
    }
    if(field==Field::ColliderShape)
    {
        using Kind=SceneEditor::ColliderKind;
        wcscpy_s(output,length,object.collider.kind==Kind::Capsule?L"Capsule":object.collider.kind==Kind::Trigger?L"Trigger":L"Hộp");
        return;
    }
    if(field==Field::Visual)
    {
        const wchar_t* value=L"Không";
        switch(object.type)
        {
        case SceneEditor::Type::Tree:value=L"Cây phát sáng";break;
        case SceneEditor::Type::Lamp:value=L"Đèn trang trí";break;
        case SceneEditor::Type::Crystal:value=L"Pha lê";break;
        case SceneEditor::Type::Cloud:value=L"Mây trang trí";break;
        case SceneEditor::Type::Model:value=object.model.data();break;
        case SceneEditor::Type::Group:value=L"Nhóm";break;
        case SceneEditor::Type::Cube:value=L"Khối hộp";break;
        case SceneEditor::Type::Camera:value=L"Camera";break;
        default:break;
        }
        wcsncpy_s(output,length,value,_TRUNCATE);return;
    }
    if(const auto* value=text(object,field)){if(!value[0])value=field==Field::Name?L"Mặc định":field==Field::Material?L"Riêng trong cảnh":field==Field::Texture?L"Ảnh gốc":L"Không";wcsncpy_s(output,length,value,_TRUNCATE);}
}

SceneEditor::Object PrefabOverrides::merge(const SceneEditor::Object& local,const SceneEditor::Object& base,const SceneEditor::Object& source,bool root,bool keep,int* count)
{
    auto result=source;
    for(int i=0;i<static_cast<int>(Field::PropertyCount);++i){const auto field=static_cast<Field>(i);if(!changed(local,base,field,root))continue;if(count)++*count;if(keep)copy(result,local,field);}
    if(keep && !local.material[0] && !base.material[0] && source.material[0] && !MaterialResource::equal(local.surface,base.surface)){result.material=local.material;result.surface=local.surface;}
    else if(local.material[0] && _wcsicmp(local.material.data(),base.material.data())==0 && _wcsicmp(local.material.data(),source.material.data())==0)result.surface=local.surface;
    if(root)result.offset=local.offset;result.anchor=local.anchor;result.prefabInstance=local.prefabInstance;result.prefabNode=local.prefabNode;result.editorId=local.editorId;return result;
}

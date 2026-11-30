#pragma once
#include "SceneEditor.h"

// Cùng một mô tả thuộc tính cho đối chiếu, hiển thị và khôi phục.
class PrefabOverrides
{
public:
    using Field=SceneEditor::PrefabField;
    static bool changed(const SceneEditor::Object& local,const SceneEditor::Object& base,Field field,bool root);
    static bool copy(SceneEditor::Object& target,const SceneEditor::Object& source,Field field);
    static int properties(const SceneEditor::Object& local,const SceneEditor::Object& base,bool root,Field* output,int capacity);
    static const wchar_t* label(Field field);
    static void valueText(const SceneEditor::Object& object,Field field,wchar_t* output,size_t length,bool precise=false);
    static SceneEditor::Object merge(const SceneEditor::Object& local,const SceneEditor::Object& base,const SceneEditor::Object& source,bool root,bool keep,int* count=nullptr);
};

#include "HierarchyView.h"
#include "StudioText.h"
#include <algorithm>
#include <cwchar>
#include <windows.h>

bool HierarchyView::setQuery(const wchar_t* text)
{
    if(!text)return false;size_t length=0;while(length<query_.size() && text[length])++length;if(length>=query_.size())return false;
    size_t first=0;while(first<length && (text[first]==L' ' || text[first]==0x3000))++first;while(length>first && (text[length-1]==L' ' || text[length-1]==0x3000))--length;
    std::array<wchar_t,Config::Editor::NAME_LENGTH> next{};
    for(size_t i=first;i<length;++i)
    {
        const unsigned c=text[i];if(c<32 || (c>=127 && c<=159))return false;
        if(c>=0xd800 && c<=0xdbff){if(i+1>=length || text[i+1]<0xdc00 || text[i+1]>0xdfff)return false;++i;}
        else if(c>=0xdc00 && c<=0xdfff)return false;
    }
    std::copy(text+first,text+length,next.begin());if(std::wcscmp(query_.data(),next.data())==0)return true;
    query_=next;folded_=query_;for(auto& c:folded_)if(c==L'đ' || c==L'Đ')c=L'd';revision_=0;return true;
}

void HierarchyView::reset(const wchar_t* text)
{
    query_.fill(0);folded_.fill(0);revision_=0;count_=0;closedCount_=0;closed_.fill(0);ids_.fill(0);children_.fill(false);matched_.fill(false);setQuery(text);
}

bool HierarchyView::matches(const wchar_t* value) const
{
    if(!query_[0])return true;if(!value || !value[0])return false;
    std::array<wchar_t,Config::Editor::PATH_LENGTH+128> folded{};size_t i=0;
    for(;value[i] && i+1<folded.size();++i)folded[i]=value[i]==L'đ' || value[i]==L'Đ'?L'd':value[i];
    return FindNLSStringEx(LOCALE_NAME_INVARIANT,FIND_FROMSTART|NORM_IGNORECASE|NORM_IGNORENONSPACE|NORM_IGNOREWIDTH,folded.data(),-1,folded_.data(),-1,nullptr,nullptr,nullptr,0)>=0;
}

void HierarchyView::refresh(const SceneEditor& scene)
{
    if(revision_==scene.revision())return;revision_=scene.revision();count_=0;matched_.fill(false);children_.fill(false);ids_.fill(0);
    for(int i=0;i<scene.count();++i){ids_[i]=scene.at(i).editorId;const int parent=scene.at(i).parent;if(parent>=0)children_[parent]=true;}
    std::array<bool,Config::Editor::MAX_OBJECTS> shown{};StudioText japanese;japanese.setJapanese(true);
    for(int i=0;i<scene.count();++i)
    {
        const auto& object=scene.at(i);wchar_t ordinal[32]{};swprintf_s(ordinal,L"%02d",i+1);
        bool match=matches(object.name.data()) || matches(scene.typeName(object.type)) || matches(japanese.get(scene.typeName(object.type))) || matches(ordinal);
        if(!match && object.type==SceneEditor::Type::CourseCloud){wchar_t cloud[128]{};swprintf_s(cloud,L"Mây · Tầng %02d",object.anchor+1);match=matches(cloud);swprintf_s(cloud,japanese.get(L"Mây · Tầng %02d"),object.anchor+1);match=match || matches(cloud);}
        matched_[i]=match;if(match){shown[i]=true;int parent=object.parent;for(int depth=0;parent>=0 && depth<Config::Editor::MAX_NODE_DEPTH;++depth){shown[parent]=true;parent=scene.at(parent).parent;}}
    }
    std::array<bool,Config::Editor::MAX_OBJECTS> hidden{},closed{};
    if(!query_[0])for(int i=0;i<scene.count();++i)closed[i]=collapsed(ids_[i]);
    for(int row=0;row<scene.count();++row)
    {
        const int index=scene.treeIndex(row);if(index<0)continue;const int parent=scene.at(index).parent;
        hidden[index]=parent>=0 && (hidden[parent] || closed[parent]);
        if(shown[index] && !hidden[index])order_[count_++]=index;
    }
}

int HierarchyView::row(int index) const
{
    for(int i=0;i<count_;++i)if(order_[i]==index)return i;return -1;
}

bool HierarchyView::collapsed(std::uint64_t id) const
{
    return id && std::find(closed_.begin(),closed_.begin()+closedCount_,id)!=closed_.begin()+closedCount_;
}

bool HierarchyView::open(std::uint64_t id)
{
    const auto end=closed_.begin()+closedCount_,found=std::find(closed_.begin(),end,id);if(found==end)return false;
    std::move(found+1,end,found);closed_[--closedCount_]=0;revision_=0;return true;
}

bool HierarchyView::setExpanded(const SceneEditor& scene,int index,bool expand)
{
    refresh(scene);if(!hasChildren(index) || (!expand && query_[0]))return false;
    const auto id=scene.at(index).editorId;if(!id)return false;
    if(expand)return open(id);if(collapsed(id))return false;
    if(closedCount_==static_cast<int>(closed_.size())){std::move(closed_.begin()+1,closed_.end(),closed_.begin());--closedCount_;}
    closed_[closedCount_++]=id;revision_=0;return true;
}

bool HierarchyView::reveal(const SceneEditor& scene,int index)
{
    if(query_[0] || index<0 || index>=scene.count())return false;bool changed=false;
    for(int parent=scene.at(index).parent,depth=0;parent>=0 && depth<Config::Editor::MAX_NODE_DEPTH;parent=scene.at(parent).parent,++depth)changed=open(scene.at(parent).editorId) || changed;
    return changed;
}

int HierarchyView::visibleAncestor(const SceneEditor& scene,int index) const
{
    for(int depth=0;index>=0 && index<scene.count() && depth<=Config::Editor::MAX_NODE_DEPTH;++depth){if(row(index)>=0)return index;index=scene.at(index).parent;}return -1;
}

bool HierarchyView::expanded(int index) const
{
    return hasChildren(index) && (query_[0] || !collapsed(ids_[index]));
}

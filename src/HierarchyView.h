#pragma once
#include "SceneEditor.h"

class HierarchyView
{
public:
    bool setQuery(const wchar_t* query);
    void reset(const wchar_t* query=L"");
    void refresh(const SceneEditor& scene);
    const wchar_t* query() const {return query_.data();}
    int count() const {return count_;}
    int at(int row) const {return row>=0 && row<count_?order_[row]:-1;}
    int row(int index) const;
    bool hasChildren(int index) const {return index>=0 && index<Config::Editor::MAX_OBJECTS && children_[index];}
    bool expanded(int index) const;
    bool setExpanded(const SceneEditor& scene,int index,bool expanded);
    bool reveal(const SceneEditor& scene,int index);
    int visibleAncestor(const SceneEditor& scene,int index) const;
    bool matched(int index) const {return index>=0 && index<Config::Editor::MAX_OBJECTS && matched_[index];}
private:
    bool matches(const wchar_t* value) const;
    bool collapsed(std::uint64_t id) const;
    bool open(std::uint64_t id);
    std::array<std::uint64_t,Config::Editor::TREE_FOLD_HISTORY> closed_{};
    std::array<std::uint64_t,Config::Editor::MAX_OBJECTS> ids_{};
    std::array<bool,Config::Editor::MAX_OBJECTS> children_{};
    int closedCount_=0;
    std::array<wchar_t,Config::Editor::NAME_LENGTH> query_{},folded_{};
    std::array<int,Config::Editor::MAX_OBJECTS> order_{};
    std::array<bool,Config::Editor::MAX_OBJECTS> matched_{};
    std::uint64_t revision_=0;
    int count_=0;
};

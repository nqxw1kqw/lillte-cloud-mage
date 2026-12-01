#include "DeveloperMode.h"
#include <algorithm>
#include <cmath>
#include <cwchar>
#include "Input.h"

int DeveloperMode::rowCount() const { return tab_==0?12:tab_==1?12:tab_==2?11:4; }
DeveloperMode::Row DeveloperMode::row(int index) const
{
    const Row environment[]={
        {L"時刻の自動進行",Item::AutoTime,Kind::Toggle}, {L"時刻の手動設定",Item::Hour,Kind::Slider,0,23.99f},
        {L"昼の背景雲",Item::Clouds,Kind::Slider}, {L"夜の背景雲",Item::NightClouds,Kind::Slider},
        {L"天の川",Item::Galaxy,Kind::Toggle}, {L"天の川の明るさ",Item::Intensity,Kind::Slider,0,1.6f},
        {L"回転速度",Item::Speed,Kind::Slider,0,Config::DEV_MAX_GALAXY_SPEED},
        {L"星の帯の幅",Item::Size,Kind::Slider,.3f,1.5f}, {L"星の帯の仰角（度）",Item::Elevation,Kind::Slider,0,60},
        {L"霧",Item::Fog,Kind::Toggle}, {L"飾り雲",Item::Scenery,Kind::Toggle},
        {L"島と遺跡",Item::Islands,Kind::Toggle}};
    const Row events[]={
        {L"蝶の表示",Item::Butterflies,Kind::Toggle}, {L"蝶の領域",Item::Region,Kind::Choice},
        {L"開始段数",Item::FirstStair,Kind::Slider,1,Config::STAIR_COUNT},
        {L"終了段数",Item::LastStair,Kind::Slider,1,Config::STAIR_COUNT},
        {L"珍しい色の蝶",Item::Rare,Kind::Toggle}, {L"足場ごとの蝶の数",Item::MothCount,Kind::Slider,0,Config::MOTH_COUNT},
        {L"エフェクトのプレビュー",Item::Preview,Kind::Toggle}, {L"昼をプレビュー",Item::Day,Kind::Button},
        {L"夕暮れをプレビュー",Item::Sunset,Kind::Button}, {L"星空をプレビュー",Item::Night,Kind::Button},
        {L"夜の蝶の領域へ移動",Item::ButterflyPreset,Kind::Button}, {L"初期設定に戻す",Item::Defaults,Kind::Button}};
    const Row testing[]={
        {L"パネルを閉じても停止",Item::Pause,Kind::Toggle}, {L"シミュレーション速度",Item::TimeScale,Kind::Slider,.1f,2},
        {L"雲の当たり判定を表示",Item::Collisions,Kind::Toggle}, {L"移動先の段数",Item::Stair,Kind::Slider,1,Config::STAIR_COUNT},
        {L"指定した段へ移動",Item::Teleport,Kind::Button}, {L"ステージ生成シード",Item::Seed,Kind::Slider,1,Config::DEV_MAX_SEED},
        {L"シードから50段を再生成",Item::Regenerate,Kind::Button}, {L"1フレーム進める（F6）",Item::Step,Kind::Button},
        {L"クリア状態をテスト",Item::Win,Kind::Button}, {L"海への落下をテスト",Item::Fall,Kind::Button},
        {L"初期設定に戻す",Item::Defaults,Kind::Button}};
    const Row display[]={
        {L"全画面表示（F11）",Item::Fullscreen,Kind::Toggle},
        {L"FPS優先（3D解像度を下げる）",Item::PreferFps,Kind::Toggle},
        {L"色調補正とブルーム",Item::PostProcess,Kind::Toggle},
        {L"空と天の川を最適化",Item::OptimizeSky,Kind::Toggle}};
    index=std::clamp(index,0,rowCount()-1);
    return tab_==0?environment[index]:tab_==1?events[index]:tab_==2?testing[index]:display[index];
}
float DeveloperMode::value(Item item) const
{
    switch(item)
    {
    case Item::Fullscreen:return fullscreen_?1.0f:0.0f;
#define DEV_VALUE(Name, field) case Item::Name: return static_cast<float>(settings_.field)
    DEV_VALUE(AutoTime,autoTime);DEV_VALUE(Hour,hour);DEV_VALUE(Clouds,clouds);DEV_VALUE(NightClouds,nightClouds);
    DEV_VALUE(Galaxy,galaxy);DEV_VALUE(Intensity,intensity);DEV_VALUE(Speed,speed);DEV_VALUE(Size,size);
    DEV_VALUE(Elevation,elevation);DEV_VALUE(Fog,fog);DEV_VALUE(Scenery,scenery);DEV_VALUE(Islands,islands);
    DEV_VALUE(Butterflies,butterflies);DEV_VALUE(Region,region);DEV_VALUE(Rare,rare);DEV_VALUE(MothCount,mothCount);
    DEV_VALUE(FirstStair,firstStair);DEV_VALUE(LastStair,lastStair);
    DEV_VALUE(Preview,preview);DEV_VALUE(Pause,pause);DEV_VALUE(TimeScale,timeScale);DEV_VALUE(Collisions,collisions);
    DEV_VALUE(Stair,stair);DEV_VALUE(Seed,seed);
    DEV_VALUE(PreferFps,preferFps);DEV_VALUE(PostProcess,postProcess);DEV_VALUE(OptimizeSky,optimizeSky);
#undef DEV_VALUE
    default:return 0;
    }
}
const wchar_t* DeveloperMode::regionLabel() const
{
    if(settings_.region==1) return L"プレイヤー周辺に表示";
    if(settings_.region==2) return L"表示しない";
    swprintf_s(regionText_,L"%d〜%d段で表示",settings_.firstStair,settings_.lastStair);
    return regionText_;
}
DeveloperMode::Command DeveloperMode::change(Item item,float value)
{
    switch(item)
    {
    case Item::Fullscreen:return Command::Fullscreen;
#define DEV_BOOL(Name, field) case Item::Name: settings_.field=!settings_.field;break
#define DEV_FLOAT(Name, field) case Item::Name: settings_.field=value;break
    DEV_BOOL(AutoTime,autoTime);DEV_BOOL(Galaxy,galaxy);DEV_BOOL(Fog,fog);DEV_BOOL(Scenery,scenery);
    DEV_BOOL(Islands,islands);DEV_BOOL(Butterflies,butterflies);DEV_BOOL(Rare,rare);DEV_BOOL(Preview,preview);
    DEV_BOOL(Pause,pause);DEV_BOOL(Collisions,collisions);
    DEV_BOOL(PreferFps,preferFps);DEV_BOOL(PostProcess,postProcess);DEV_BOOL(OptimizeSky,optimizeSky);
    DEV_FLOAT(Clouds,clouds);DEV_FLOAT(NightClouds,nightClouds);DEV_FLOAT(Intensity,intensity);
    DEV_FLOAT(Speed,speed);DEV_FLOAT(Size,size);DEV_FLOAT(Elevation,elevation);DEV_FLOAT(TimeScale,timeScale);
#undef DEV_BOOL
#undef DEV_FLOAT
    case Item::Hour: settings_.hour=value;settings_.autoTime=false;break;
    case Item::Region: settings_.region=(settings_.region+1)%3;break;
    case Item::FirstStair:settings_.firstStair=static_cast<int>(std::lround(value));settings_.lastStair=std::max(settings_.lastStair,settings_.firstStair);break;
    case Item::LastStair:settings_.lastStair=static_cast<int>(std::lround(value));settings_.firstStair=std::min(settings_.firstStair,settings_.lastStair);break;
    case Item::MothCount:settings_.mothCount=static_cast<int>(std::lround(value));break;
    case Item::Stair:settings_.stair=static_cast<int>(std::lround(value));break;
    case Item::Seed:settings_.seed=static_cast<int>(std::lround(value));break;
    case Item::Day:settings_.autoTime=false;settings_.hour=12;break;
    case Item::Sunset:settings_.autoTime=false;settings_.hour=17.25f;break;
    case Item::Night:settings_.autoTime=false;settings_.hour=23;settings_.galaxy=true;break;
    case Item::ButterflyPreset:settings_.autoTime=false;settings_.hour=23;settings_.region=0;
        settings_.butterflies=true;settings_.rare=true;settings_.mothCount=Config::MOTH_COUNT;return Command::ButterflyPreset;
    case Item::Teleport:return Command::Teleport;
    case Item::Regenerate:return Command::Regenerate;
    case Item::Step:return Command::Step;
    case Item::Win:return Command::Win;
    case Item::Fall:return Command::Fall;
    case Item::Defaults:settings_=Settings{};previewOffset_=0;break;
    }
    return Command::None;
}
const wchar_t* DeveloperMode::description() const
{
    switch(row(focus_).item)
    {
    case Item::Hour:return L"時刻を選ぶと手動設定に切り替わります。";
    case Item::Pause:return L"パネルを閉じても停止。F6で1フレームずつ進みます。";
    case Item::Preview:return L"プレイヤーと物理演算を止め、エフェクトだけを再生します。";
    case Item::Teleport:return L"速度をリセットし、選んだ段へ安全に移動します。";
    case Item::Regenerate:return L"選んだシードで新しいステージを生成します。";
    case Item::Win:return L"最終段へ移動し、実際のクリア判定を実行します。";
    case Item::Fall:return L"雲の外へ移動。パネルを閉じると落下します。";
    case Item::Fullscreen:return L"F11でプレイを継続したまま全画面を切り替えます。";
    case Item::PreferFps:return L"3D描画を最大Full HDに抑え、文字の鮮明さを保ちます。";
    case Item::PostProcess:return L"3Dシーンに色調補正とブルームを適用します。";
    case Item::OptimizeSky:return L"空の背景を半分の解像度で描画。星・月・太陽は鮮明に表示。";
    case Item::Defaults:return L"現在位置とプレイ状態を保ち、テスト設定を初期化します。";
    case Item::Region:return L"段数に連動・プレイヤー周辺に表示・非表示から選びます。";
    default:return L"スライダーをドラッグするか、矢印キーで調整。";
    }
}

DeveloperMode::Command DeveloperMode::update(const Input& input,float dt)
{
    if(!input.windowActive()){dragging_=-1;return Command::None;}
    if(input.developerPressed()) { open_=!open_;enabled_=true;dragging_=-1;focus_=0;hover_=-1;return Command::None; }
    if(open_ && input.quitPressed()) {open_=false;dragging_=-1;return Command::None;}
    if(enabled_ && input.developerStepPressed()) return Command::Step;
    if(!open_) return Command::None;
    if(input.uiPressed(Input::UiAction::NextTab))
    {
        tab_=(tab_+(input.sprintHeld()?Config::DEV_TAB_COUNT-1:1))%Config::DEV_TAB_COUNT;
        focus_=0;dragging_=-1;hover_=-1;return Command::None;
    }
    if(input.uiPressed(Input::UiAction::Down)) focus_=(focus_+1)%rowCount();
    if(input.uiPressed(Input::UiAction::Up)) focus_=(focus_+rowCount()-1)%rowCount();
    const bool left=input.uiPressed(Input::UiAction::Left),right=input.uiPressed(Input::UiAction::Right);
    if(left || right || input.uiPressed(Input::UiAction::Activate))
    {
        const auto current=row(focus_);feedback_=current.label;
        if(current.kind==Kind::Button && !input.uiPressed(Input::UiAction::Activate)) return Command::None;
        if(current.kind!=Kind::Slider) return change(current.item,0);
        if(left || right)
        {
            float step=(current.max-current.min)/20;
            if(current.item==Item::Stair || current.item==Item::Seed || current.item==Item::MothCount || current.item==Item::FirstStair || current.item==Item::LastStair || current.item==Item::Elevation) step=1;
            if(current.item==Item::Hour) step=.25f;
            if(current.item==Item::Speed) step=.005f;
            return change(current.item,std::clamp(value(current.item)+(right?step:-step),current.min,current.max));
        }
    }
    if(settings_.preview) previewOffset_+=std::clamp(dt,0.0f,Config::MAX_DT);
    const int x=input.pointerX(),y=input.pointerY();
    hover_=(y>=Config::DEV_ROW_Y && y<Config::DEV_ROW_Y+rowCount()*Config::DEV_ROW_H &&
            x>=Config::DEV_PANEL_X+16 && x<Config::DEV_PANEL_X+Config::DEV_PANEL_W-16)?(y-Config::DEV_ROW_Y)/Config::DEV_ROW_H:-1;
    if(!input.leftHeld()) dragging_=-1;
    if(input.leftPressed())
    {
        if(x>=Config::DEV_PANEL_X+Config::DEV_PANEL_W-56 && x<Config::DEV_PANEL_X+Config::DEV_PANEL_W-16 && y>=Config::DEV_PANEL_Y+12 && y<Config::DEV_PANEL_Y+48)
        {open_=false;dragging_=-1;return Command::None;}
        if(y>=Config::DEV_TAB_Y && y<Config::DEV_TAB_Y+Config::DEV_TAB_H && x>=Config::DEV_PANEL_X && x<Config::DEV_PANEL_X+Config::DEV_PANEL_W)
        {tab_=std::clamp((x-Config::DEV_PANEL_X)/(Config::DEV_PANEL_W/Config::DEV_TAB_COUNT),0,Config::DEV_TAB_COUNT-1);focus_=0;dragging_=-1;return Command::None;}
        const int index=(y-Config::DEV_ROW_Y)/Config::DEV_ROW_H;
        if(y>=Config::DEV_ROW_Y && index<rowCount() && x>=Config::DEV_PANEL_X && x<Config::DEV_PANEL_X+Config::DEV_PANEL_W)
        {
            const auto current=row(index);
            focus_=index;feedback_=current.label;
            if(current.kind==Kind::Slider) {if(x>=Config::DEV_TRACK_X) dragging_=index;}
            else return change(current.item,0);
        }
    }
    if(dragging_>=0 && input.leftHeld())
    {
        const auto current=row(dragging_);
        const float fraction=std::clamp(static_cast<float>(x-Config::DEV_TRACK_X)/Config::DEV_TRACK_W,0.0f,1.0f);
        return change(current.item,current.min+(current.max-current.min)*fraction);
    }
    return Command::None;
}

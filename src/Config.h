#pragma once

#include <array>

// Gợi ý GPU rời cho laptop Optimus; launcher vẫn kiểm tra LUID thực tế.
#ifdef _WIN32
extern "C" {
    __declspec(selectany) __declspec(dllexport) unsigned long NvOptimusEnablement=1;
    __declspec(selectany) __declspec(dllexport) int AmdPowerXpressRequestHighPerformance=1;
}
#endif

// Toàn bộ hằng số chỉnh được của game. Số liệu lấy theo bản Three.js tham chiếu
// (phu_thuy_adventures.md). Trục Z đã đổi dấu: DxLib dùng hệ tay trái nên
// "phía trước" là +Z (z_dx = -z_three).
namespace Config
{
    // Phiên bản DxLib đã kiểm thử. Đổi phiên bản phải được người dùng cho phép.
    constexpr const wchar_t* DXLIB_VERSION_USED = L"3.24f";

    // ===== Cửa sổ =====
    constexpr int WINDOW_W = 1280;
    constexpr int WINDOW_H = 720;
    namespace Editor
    {
        constexpr int MAX_OBJECTS=128, HISTORY=32, LIST_ROWS=13;
        constexpr int LEFT_W=240, RIGHT_X=1000, TOP=84, BOTTOM=650;
        constexpr int LIST_Y=124, ROW_H=32, FIELD_Y=144, FIELD_H=48;
        constexpr float POSITION_STEP=0.5f, ROTATION_STEP=15.0f, SCALE_STEP=0.1f;
        constexpr float MIN_SCALE=0.1f, MAX_SCALE=8.0f, MAX_OFFSET=2000.0f;
        constexpr float CAMERA_SPEED=24.0f, PICK_RADIUS=2.5f, GRID=0.5f;
        constexpr const wchar_t* SCENE_PATH=L"assets/scenes/dxlib-scene.txt";
        constexpr int FORMAT_VERSION=12;
        constexpr int MATERIAL_FORMAT_VERSION=3,MAX_MATERIAL_BYTES=16384;
        constexpr int MAX_TEXTURE_SIZE=4096;
        constexpr int PREFAB_FORMAT_VERSION=2,MAX_PREFAB_BYTES=2*1024*1024;
        constexpr unsigned long long PREFAB_ID_MAX=0x7fffffffULL;
        constexpr int MAX_PREFAB_BASELINE_BYTES=8*1024*1024,MAX_SCENE_BYTES=16*1024*1024;
        constexpr float ALPHA_CUTOFF_DEFAULT=0.5f,ALPHA_CUTOFF_STEP=0.05f,OPACITY_DEFAULT=1.0f,OPACITY_STEP=0.05f;
        constexpr int ALPHA_CHANNEL_MAX=255;
        constexpr float MIN_UV_TILE=0.1f,MAX_UV_TILE=16,MAX_UV_OFFSET=16,UV_STEP=0.1f,TEXTURE_WORLD_SIZE=2;
        constexpr float MATERIAL_STEP=0.1f,MAX_EMISSION=4.0f,MAX_SURFACE_EFFECT=3.0f;
        constexpr int SELECTION_SEGMENTS=32;
        constexpr std::array<float,13> PICK_CENTER_Y{{-3.0f,3.0f,1.8f,1.7f,0.3f,2.0f,0.0f,0.3f,1.7f,0.0f,0.0f,0.0f,0.0f}};
        constexpr std::array<float,13> PICK_RADII{{18.0f,3.4f,2.0f,2.0f,3.3f,3.0f,1.0f,11.1f,2.2f,1.74f,1.0f,1.0f,4.0f}};
        constexpr float MIN_GAME_FACTOR=0.25f,MAX_GAME_FACTOR=3.0f,GAME_FACTOR_STEP=0.1f;
        constexpr int MAX_SCRIPT_CLASSES=32;
        constexpr float MAX_SCRIPT_VALUE=1000,DEFAULT_SPIN_SPEED=45,DEFAULT_SCRIPT_RATE=1;
        constexpr float CONTROLLER_SPEED=6,CONTROLLER_GRAVITY=18,CONTROLLER_JUMP=8;
        constexpr int NAME_LENGTH=64, PATH_LENGTH=512, MAX_ASSETS=256;
        constexpr int STUDIO_TREE_Y=158, STUDIO_TREE_ROWS=11, STUDIO_TREE_ROW_H=26;
        constexpr int STUDIO_ASSET_Y=548, STUDIO_ASSET_ROWS=4, STUDIO_ASSET_ROW_H=30;
        constexpr int STUDIO_FIELD_Y=218, STUDIO_FIELD_H=27, STUDIO_FIELDS=10;
        constexpr float MODEL_HEIGHT=4.0f;
        constexpr int MAX_NODE_DEPTH=8;
        constexpr int TREE_FOLD_HISTORY=MAX_OBJECTS*HISTORY;
        constexpr float MIN_WORLD_SCALE=0.001f,MAX_WORLD_SCALE=64.0f;
        constexpr unsigned STOP_TIMEOUT_MS=3000;
        constexpr const wchar_t* PROJECT_PATH=L"CrowWorld.dxproject";
        constexpr const wchar_t* PROJECT_SCENE=L"assets/scenes/MahoutsukaiNoHimitsu.scene";
        constexpr const wchar_t* STUDIO_TITLE=L"Crow Engine · DxLib";
        constexpr int POINT_LIGHTS=4;
        constexpr float LIGHT_POWER=1.0f,LIGHT_RANGE=12.0f,MAX_LIGHT_POWER=4.0f,MAX_LIGHT_RANGE=100.0f;
        constexpr float LIGHT_FALLOFF=8.0f,LIGHT_COLOR_STEP=0.1f;
        constexpr float MIN_COLLIDER_HALF=0.1f,MAX_COLLIDER_HALF=100.0f;
    }
    // Vùng vẽ và vùng bấm dùng chung để đổi bố cục không làm lệch thao tác.
    namespace Studio
    {
        struct Rect
        {
            int x,y,w,h;
            constexpr bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
        };
        constexpr int LEFT_W=220, RIGHT_X=980, DOCK_Y=504, STATUS_Y=696;
        constexpr Rect VIEWPORT{LEFT_W,96,RIGHT_X-LEFT_W,384};
        constexpr Rect NEW_PROJECT{8,34,52,28},OPEN_PROJECT{64,34,52,28},SAVE{120,34,52,28},IMPORT{180,34,104,28};
        constexpr Rect RUN{530,34,94,28},STOP{628,34,94,28};
        constexpr Rect UNDO{748,34,76,28},REDO{828,34,76,28},FOCUS{908,34,64,28};
        constexpr Rect GROUP{148,72,64,20},TREE_PREVIOUS{12,466,90,28},TREE_NEXT{110,466,98,28};
        constexpr Rect LANGUAGE_VI{1092,34,64,28},LANGUAGE_JA{1160,34,110,28};
        constexpr Rect SELECT_TOOL{360,72,50,20},MOVE_TOOL{414,72,76,20},ROTATE_TOOL{494,72,58,20},SCALE_TOOL{556,72,68,20},HELP{628,72,84,20};
        constexpr Rect GUIDE_TAB{240,508,112,28};
        constexpr Rect COMPONENTS_TAB{356,508,124,28};
        constexpr std::array<Rect,8> COMPONENT_ACTIONS{{{16,550,222,38},{258,550,222,38},{500,550,222,38},{742,550,222,38},
            {16,604,222,38},{258,604,222,38},{500,604,222,38},{742,604,222,38}}};
        constexpr Rect ASSETS_TAB{8,508,112,28},MESSAGES_TAB{124,508,112,28};
        constexpr Rect REFRESH{652,508,72,28},ASSET_PREVIOUS{732,508,110,28},ASSET_NEXT{850,508,116,28};
        constexpr Rect ATTACH_MODEL{490,508,156,28},FIT_COLLIDER{996,414,130,28},EDIT_COLLIDER{1134,414,130,28};
        constexpr Rect SCRIPT_SOURCE{996,386,130,28},SCRIPT_GUIDE{1134,386,130,28};
        constexpr Rect MATERIAL_TAB{992,180,86,24},TEXTURE_TAB{1082,180,86,24},RESOURCE_TAB{1172,180,96,24},MATERIAL_RESET{1134,444,134,28};
        constexpr Rect CHOOSE_TEXTURE{996,248,130,28},CLEAR_TEXTURE{1134,248,130,28};
        constexpr Rect MODEL_FOLDER{6,576,168,26},TEXTURE_FOLDER{6,606,168,26},MATERIAL_FOLDER{6,636,168,26},PREFAB_FOLDER{6,666,168,26};
        constexpr Rect IMPORT_TEXTURE{490,508,156,28},SAVE_PREFAB{490,508,156,28};
        constexpr int TEXTURE_FIELD_OFFSET=64;
        constexpr Rect TREE_SEARCH{8,102,174,24},TREE_CLEAR{186,102,26,24},TREE_ROOT{6,132,100,22},TREE_PICK_PARENT{112,132,102,22};
        constexpr int TREE_DRAG_PIXELS=6,TREE_SCROLL_EDGE=12;
        constexpr int TREE_INDENT=12,TREE_INDENT_LEVELS=3,TREE_DISCLOSURE_WIDTH=22;
        constexpr Rect treeDisclosure(int depth,int y) {return {8+(depth<TREE_INDENT_LEVELS?depth:TREE_INDENT_LEVELS)*TREE_INDENT,y,TREE_DISCLOSURE_WIDTH,Editor::STUDIO_TREE_ROW_H};}
        constexpr float TREE_EXPAND_DELAY=.65f;
        constexpr float TREE_SCROLL_DELAY=.25f,HIERARCHY_POSE_EPSILON=.001f,HIERARCHY_GIMBAL_EPSILON=.00001f;
        constexpr Rect INSPECTOR_NAME{1016,102,252,28},ENTRY_BOX{16,584,948,36},ENTRY_APPLY{16,650,148,30},ENTRY_CANCEL{172,650,148,30};
        constexpr Rect PREFAB_OPEN{996,360,272,24},PREFAB_BACK{232,482,140,20},PREFAB_DOCUMENT_SAVE{380,482,140,20},EDIT_PREFAB_ASSET{6,544,168,26};
        constexpr Rect PREFAB_CHANGES{996,386,272,26},PREFAB_UPDATE{996,418,130,28},PREFAB_REVERT{1134,418,134,28},PREFAB_APPLY{996,452,130,28},PREFAB_UNPACK{1134,452,134,28};
        constexpr int OVERRIDE_ROWS=3,OVERRIDE_ROW_Y=568,OVERRIDE_ROW_H=30,OVERRIDE_ACTION_X=838,OVERRIDE_ACTION_W=130,OVERRIDE_ACTION_H=26,OVERRIDE_VALUE_LENGTH=Editor::PATH_LENGTH+16;
        constexpr Rect OVERRIDE_PREVIOUS{652,508,100,28},OVERRIDE_NEXT{756,508,100,28};
        constexpr Rect CREATE_MATERIAL{996,282,130,28},CHOOSE_MATERIAL{1134,282,130,28},DETACH_MATERIAL{996,320,268,28};
        constexpr int ASSET_X=188,ASSET_COL_W=390,ASSET_COLS=2,ASSET_PAGE=ASSET_COLS*Editor::STUDIO_ASSET_ROWS;
        constexpr Rect SEED_MINUS{330,482,24,20},SEED_PLUS{356,482,24,20};
        constexpr Rect STAIR_MINUS{500,482,24,20},STAIR_PLUS{526,482,24,20};
        constexpr Rect HOUR_MINUS{644,482,24,20},HOUR_PLUS{670,482,24,20};
        constexpr Rect GAME_VIEW{726,482,240,20};
        constexpr int INSPECTOR_X=992,INSPECTOR_TAB_Y=150,INSPECTOR_TAB_W=69,INSPECTOR_TAB_H=28;
        constexpr int GRID_EXTENT=100,GRID_STEP=1,GRID_MAJOR=10;
        constexpr int GRID_MINOR_COLOR=0x34383e,GRID_MAJOR_COLOR=0x4a5058,WORLD_BACKGROUND=0x20252d;
        constexpr float WORLD_CAMERA_HEIGHT=5,WORLD_CAMERA_Z=-12,WORLD_CAMERA_PITCH=20;
        constexpr int VALUE_X=1100,VALUE_W=92,MINUS_X=1198,PLUS_X=1234,ADJUST_W=28,FIELD_CONTROL_H=26;
        constexpr Rect DUPLICATE{992,510,132,30},ERASE{1132,510,136,30};
        constexpr std::array<Rect,4> ADD{{{992,584,132,30},{1132,584,136,30},{992,620,132,30},{1132,620,136,30}}};
        constexpr int BACKGROUND=0x202020,PANEL=0x303030,HEADER=0x282828,TOOLBAR=0x383838;
        constexpr int BORDER=0x191919,CONTROL=0x454545,HOVER=0x535353,INPUT=0x222222;
        constexpr int TEXT=0xe8e8e8,MUTED=0xbcbcbc,DISABLED=0x929292,ACCENT=0x74baff,SELECTION=0x315b80;
        constexpr int SUCCESS=0xa3d5ad;
        constexpr int MESSAGE_ROWS_Y=552,MESSAGE_ROW_H=38;
        constexpr const wchar_t* LANGUAGE_FILE=L".aika-studio-ui";
        constexpr const wchar_t* JAPANESE_FONT=L"Yu Gothic UI";
        constexpr const wchar_t* JAPANESE_FONT_FALLBACK=L"Meiryo UI";
        constexpr float ZOOM_RATE=0.14f,MIN_DISTANCE=2.0f,MAX_DISTANCE=500.0f,FRAME_RADIUS=2.8f;
        constexpr float PLAYER_FRAME_FACTOR=1.5f;
        constexpr float MIN_PITCH=-1.4f,MAX_PITCH=1.4f,FAST_MULTIPLIER=3.0f;
        constexpr float DOUBLE_CLICK_SECONDS=0.35f;
        constexpr int DOUBLE_CLICK_PIXELS=6;
        constexpr float GIZMO_PIXELS=88.0f,GIZMO_MIN_PIXELS=12.0f,GIZMO_HIT_PIXELS=8.0f,GIZMO_TIP_HIT_PIXELS=11.0f;
        constexpr float GIZMO_SHAFT_START=0.18f,GIZMO_EPSILON=0.0001f;
        constexpr int GIZMO_LINE=3,GIZMO_OUTLINE=5,GIZMO_TIP=10,GIZMO_TIP_HALF=5,GIZMO_LABEL=14,GIZMO_CENTER=4;
        constexpr std::array<int,3> GIZMO_COLORS{{0xf08080,0x85dfa0,0x82bbff}};
        constexpr int GIZMO_ACTIVE=0xffd079;
        constexpr int POINTER_EVENT_BUDGET=64;
        constexpr int ROTATION_SEGMENTS=64,SCALE_BOX=7;
        constexpr int COLLIDER_HANDLE=6,COLLIDER_HIT=10;
        constexpr float ROTATION_PLANE_EPSILON=0.12f,SCALE_DRAG_RATE=0.8f,TRANSFORM_FRAME_FACTOR=1.4f;
        constexpr float SCALE_CENTER_DIAGONAL=0.70710678f,SCALE_EXPONENT_LIMIT=12.0f,SCALE_HIERARCHY_MARGIN=0.000001f;
    }
    namespace ScenePhysics
    {
        constexpr float BODY_RADIUS=0.35f,BODY_HEIGHT=1.8f;
        constexpr float SKIN=0.001f,EPSILON=0.00001f,MIN_FLOOR_Y=0.6f;
        constexpr int SLIDE_STEPS=4;
    }
    constexpr int COLOR_BIT_DEPTH = 32;
    constexpr int MSAA_SAMPLES = 4;
    constexpr int MSAA_SAMPLES_LOW_VRAM = 2;
    constexpr int MSAA_QUALITY = 0;
    constexpr unsigned long long DISCRETE_VRAM_THRESHOLD_BYTES = 1024ULL * 1024ULL * 1024ULL;
    constexpr const wchar_t* GAME_TITLE = L"魔法使いの秘密";
    constexpr const wchar_t* GAME_TITLE_VI = L"Bí mật của phù thủy";
    constexpr const wchar_t* WINDOW_TITLE = GAME_TITLE;

    // Cảnh 3D có thể giảm cỡ; chữ và thao tác chuột luôn ở bộ đệm gốc.
    namespace Effects
    {
        constexpr bool PREFER_FPS = false, POST_PROCESS = true, OPTIMIZE_SKY = true;
        constexpr int PIXEL_BUDGET = 1920 * 1080;
        constexpr int CONSTANT_SLOT = 8, GALAXY_CONSTANT_SLOT = 9;
        constexpr int BLOOM_DIVISOR = 4;
        constexpr float BLOOM_THRESHOLD = 0.85f, BLOOM_KNEE = 0.35f;
        constexpr float BLOOM_STRENGTH = 0.12f, EXPOSURE = 1.0f, TONE_STRENGTH = 0.25f;
        constexpr float SHARPEN = 0.15f, SKY_SCALE = 0.5f;
        constexpr float BUTTERFLY_NEAR_DISTANCE = 25.0f;
        constexpr int BUTTERFLY_NEAR_HZ = 30, BUTTERFLY_FAR_HZ = 15, BUTTERFLY_POSE_PHASES = 8;
        constexpr int LOADING_STEPS = 21;
        constexpr const wchar_t* EXTRACT_SHADER = L"assets/shaders/post_extract.pso";
        constexpr const wchar_t* BLUR_SHADER = L"assets/shaders/post_blur.pso";
        constexpr const wchar_t* COMPOSITE_SHADER = L"assets/shaders/post_composite.pso";
        constexpr const wchar_t* GALAXY_VERTEX = L"assets/shaders/galaxy.vso";
        constexpr const wchar_t* GALAXY_PIXEL = L"assets/shaders/galaxy.pso";
        constexpr const wchar_t* SKY_BASE_SHADER = L"assets/shaders/sky_base.pso";
        constexpr const wchar_t* SKY_DETAIL_SHADER = L"assets/shaders/sky_detail.pso";
    }

    // Hai đường mô phỏng dùng chung một bước để kết quả đáp không tùy FPS.
    constexpr double PHYSICS_DT = 1.0 / 60.0;
    constexpr float MAX_DT = 0.05f;
    constexpr int DEV_PANEL_X = 620, DEV_PANEL_Y = 24, DEV_PANEL_W = WINDOW_W-DEV_PANEL_X-24;
    constexpr int DEV_TAB_Y = DEV_PANEL_Y+64, DEV_TAB_H = 36;
    constexpr int DEV_ROW_Y = 136, DEV_ROW_H = 39;
    constexpr int DEV_TRACK_X = 1000, DEV_TRACK_W = 216;
    constexpr int DEV_MAX_SEED = 9999;
    constexpr int DEV_TAB_COUNT = 4;
    constexpr float DEV_MAX_GALAXY_SPEED = 0.30f;
    namespace Ui
    {
        constexpr int SAFE=24, RADIUS=12;
        constexpr int PANEL=0x111b2c, SURFACE=0x1c2940, HOVER=0x263750, BORDER=0x5f718b;
        constexpr int TEXT=0xf2f3f7, MUTED=0xb7c2d2, GOLD=0xf4d39b, GOLD_DARK=0x2d261c;
        constexpr int SUCCESS=0xa7d4bd, WARNING=0xeaa89e, LAVENDER=0xc4b8ed;
        constexpr int CAPTION_SIZE=13, METRIC_SIZE=32;
    }

    // ===== Nhảy và bay =====
    constexpr float JUMP_VY = 11.4f;
    constexpr float JUMP_STAND_SPEED = 10.0f;
    constexpr float JUMP_RUN_SPEED = 16.0f;
    constexpr float JUMP_RUNUP_DISTANCE = 2.5f;
    constexpr float GROUND_MOVE_SPEED = 7.0f;
    constexpr float SPRINT_MOVE_SPEED = 11.0f;
    constexpr float JUMP_SPRINT_SPEED = 21.0f;
    constexpr float DOUBLE_JUMP_VY = 10.8f;
    constexpr int MAX_PLAYER_JUMPS = 2;
    constexpr float GROUND_ACCELERATION = 56.0f;
    constexpr float JUMP_BUFFER_TIME = 0.12f;
    constexpr float GROUND_TURN_SPEED = 2.2f;  // radian mỗi giây
    constexpr float GROUND_STEP_HEIGHT = 0.55f;
    constexpr int GROUND_FOOTING_SUBSTEPS = 8;
    constexpr float AIR_STEER_RATE = 3.0f;
    constexpr float GRAVITY = 18.0f;

    // ===== Đáp và nảy =====
    // Đáp cùng độ cao với lực rơi giữ nguyên thường không nảy.
    constexpr float BOUNCE_IMPACT_MIN = 13.0f;
    constexpr float BOUNCE_FACTOR = 0.4f;
    // Khóa chuyển động ngang khi nảy để phù thủy rơi lại đúng điểm chạm.
    constexpr int MAX_BOUNCES = 3;

    // Mặt biển cũng là ngưỡng thua.
    constexpr float SEA_Y = -20.0f;

    // ===== Nghiêng người khi bay =====
    constexpr float TILT_FACTOR = 0.03f;
    constexpr float TILT_MAX = 0.6f;

    // ===== Mây =====
    struct CloudModel
    {
        const wchar_t* path;
        float scaleX, scaleY, scaleZ;
        const wchar_t* alphaMaterial = nullptr;
    };
    // Năm mẫu đầu có mặt chạy. Cả bộ v2 đều lấy mặt trên (Y=0) làm gốc.
    constexpr std::array CLOUD_MODELS{
        CloudModel{L"assets/models/clouds_v2/sc_stratocumulus.x", 19.0f / 9.0f, 1.25f, 22.0f / 5.5f},
        CloudModel{L"assets/models/clouds_v2/cu_mediocris.x", 17.0f / 5.2f, 1.05f, 22.0f / 4.0f},
        CloudModel{L"assets/models/clouds_v2/cu_humilis.x", 15.0f / 3.0f, 1.30f, 22.0f / 2.4f},
        CloudModel{L"assets/models/clouds_v2/ac_lenticularis.x", 17.5f / 6.5f, 1.35f, 22.0f / 4.0f},
        CloudModel{L"assets/models/clouds_v2/nlc_noctilucent.x", 18.0f / 7.08f, 1.25f, 22.0f / 4.06f},
        CloudModel{L"assets/models/clouds_v2/cu_congestus.x", 2.8f, 1.8f, 2.6f},
        CloudModel{L"assets/models/clouds_v2/ac_floccus.x", 2.5f, 1.8f, 2.7f},
        CloudModel{L"assets/models/clouds_v2/ci_fibratus.x", 2.9f, 2.8f, 3.0f, L"cv2_cirrus"},
        CloudModel{L"assets/models/clouds_v2/cb_incus.x", 2.9f, 2.2f, 2.5f},
        CloudModel{L"assets/models/clouds_v2/ns_virga.x", 2.3f, 2.1f, 2.2f, L"cv2_virga"}
    };
    constexpr size_t CLOUD_PLATFORM_COUNT = 5;
    constexpr float CLOUD_HALF_W = 9.6f;
    constexpr float CLOUD_HALF_D = 11.1f;
    constexpr float CLOUD_TOP_OFFSET = 4.0f;
    constexpr float CLOUD_BOTTOM_OFFSET = -8.0f;
    constexpr float CLOUD_CONTACT_EPSILON = 0.0001f;
    constexpr int REST_ISLAND_ID = 9;
    constexpr int SLIDING_CLOUD_ID = 13;
    constexpr int TRIAL_FIRST_ID = 10;
    constexpr int TRIAL_LAST_ID = 14;
    constexpr float REST_TOP = 2.4f;
    constexpr float REST_DROP = 18.0f;
    constexpr float REST_BENCH_X = -5.5f;
    constexpr float REST_BENCH_Z = -6.0f;
    constexpr float REST_BENCH_HALF_W = 2.2f;
    constexpr float REST_BENCH_HALF_D = 0.8f;
    constexpr float REST_BENCH_SEAT = 3.0f;
    constexpr float REST_BENCH_BACK = 3.8f;
    constexpr float REST_BENCH_BACK_HALF_D = 0.15f;
    constexpr float REST_NOTE_RADIUS = 4.0f;
    constexpr float SLIDING_AMPLITUDE = 3.0f;
    constexpr float SLIDING_PERIOD = 8.0f;
    constexpr int REST_GRASS_COLOR = 0x7ea68c;
    constexpr int REST_STONE_COLOR = 0x7882a1;
    constexpr int REST_PATH_COLOR = 0xd6d4cc;
    constexpr int REST_WOOD_COLOR = 0x795875;
    constexpr int REST_LAMP_COLOR = 0xffd39b;
    constexpr float REST_LAMP_X = 11.0f;
    constexpr float REST_LAMP_Z = -7.0f;
    constexpr float REST_LAMP_HEIGHT = 7.0f;
    constexpr float CLOUD_HEIGHT_GRID_STEP = 0.35f;
    constexpr int CLOUD_HEIGHT_COLS = static_cast<int>(2*CLOUD_HALF_W/CLOUD_HEIGHT_GRID_STEP)+2;
    constexpr int CLOUD_HEIGHT_ROWS = static_cast<int>(2*CLOUD_HALF_D/CLOUD_HEIGHT_GRID_STEP)+2;
    constexpr int CLOUD_CONTACT_SUBSTEPS = 4;
    constexpr int CLOUD_CONTACT_BISECTIONS = 12;
    constexpr float CLOUD_CROWN_HEIGHT = 1.35f;
    constexpr float CLOUD_LOBE_HEIGHT = 2.2f;
    constexpr float CLOUD_LOBE_SHARPNESS = 0.9f;
    constexpr float CLOUD_SOURCE_RELIEF = 0.35f;
    constexpr int CLOUD_SURFACE_SMOOTH_PASSES = 8;
    constexpr float CLOUD_RIPPLE_HEIGHT = 0.12f;
    constexpr float CLOUD_SHELL_DEPTH = 3.0f;
    constexpr float CLOUD_SHELL_EDGE = 0.8f;
    constexpr int CLOUD_SHELL_RINGS = 6;
    constexpr std::array CLOUD_SURFACE_COLORS{0xeff3ff,0xf3f5ff,0xeaf2ff,0xe3ebff,0xa8c7ff};
    constexpr float CLOUD_DRIFT_X = 0.80f;
    constexpr float CLOUD_DRIFT_Y = 0.36f;
    constexpr float CLOUD_DRIFT_Z = 0.52f;
    constexpr float CLOUD_DRIFT_RATE_X = 0.81f;
    constexpr float CLOUD_DRIFT_RATE_Y = 1.30f;
    constexpr float CLOUD_DRIFT_RATE_Z = 0.68f;
    constexpr float CLOUD_DRIFT_PHASE = 1.83f;

    struct CloudPuff
    {
        float x, y, z;
        float rx, ry, rz;
    };
    // Các múi nằm dưới bệ, để mặt chạy của model luôn giữ nguyên.
    constexpr std::array CLOUD_PUFFS{
        CloudPuff{-3.8f, -2.0f, -3.8f, 3.4f, 1.65f, 3.9f},
        CloudPuff{ 2.9f, -2.5f, -4.1f, 3.8f, 2.15f, 3.6f},
        CloudPuff{-4.2f, -1.9f,  1.0f, 3.2f, 1.50f, 4.1f},
        CloudPuff{ 0.1f, -2.9f, -0.1f, 4.2f, 2.50f, 4.8f},
        CloudPuff{ 4.1f, -2.2f,  2.1f, 2.8f, 1.85f, 3.6f},
        CloudPuff{-2.1f, -2.2f,  5.2f, 3.5f, 1.85f, 3.6f},
        CloudPuff{ 2.4f, -1.85f, 5.7f, 3.2f, 1.50f, 3.4f}
    };
    constexpr float CLOUD_PUFF_SURFACE_CLEARANCE = 1.15f;
    constexpr float CLOUD_PUFF_OUTSIDE_CAP = -2.30f;
    constexpr int CLOUD_PUFF_SLICES = 18;
    constexpr int CLOUD_PUFF_RINGS = 10;
    // Chỉ dùng mặt đủ thoải để đứng. Loại vách nghiêng trên 45 độ.
    constexpr float CLOUD_MAX_LANDING_SLOPE_SQUARED = 1.0f;
    constexpr int CLOUD_DECOR_PER_PLATFORM = 2;
    constexpr bool CLOUD_DECOR_ENABLED = false;
    constexpr float CLOUD_DECOR_SIDE = 44.0f;
    constexpr float CLOUD_SCENERY_CLEARANCE = 32.0f;
    constexpr float CLOUD_DECOR_SIDE_VARIATION = 4.0f;
    constexpr size_t CLOUD_LANDMARK_MODEL = 8;
    constexpr float CLOUD_DECOR_LANDMARK_MARGIN = 14.0f;
    constexpr float CLOUD_DECOR_DEPTH = 13.0f;
    constexpr float CLOUD_DECOR_UP = 14.0f;
    constexpr float CLOUD_DECOR_DOWN = -8.0f;
    constexpr float DESPAWN_BEHIND = 40.0f;
    // Chừa thêm ô cho mây mới sinh và phần mép còn trong tầm người chơi.
    constexpr int STAIR_COUNT = 50;
    constexpr int CLOUD_POOL_SIZE = STAIR_COUNT;
    enum class CloudMotion { Static, Sine, Triangle, DoublePulse, Irregular };
    struct StepProfile
    {
        CloudMotion motion;
        float amplitude,period,phase,collapseSeconds;
        bool fades,colorCycle;
        const wchar_t* name;
        const wchar_t* hint;
    };
    constexpr float FADE_CYCLE = 6.0f;
    constexpr float FADE_SOLID_FRACTION = 0.65f;
    constexpr float FADE_OCCUPANT_GRACE = 0.20f;
    constexpr int CHECKPOINT_INTERVAL = 5;
    constexpr std::array<StepProfile,STAIR_COUNT> LEVEL_STEPS{{
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"旅立ち",L"WASDで移動、マウスで周囲を見渡す。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"まっすぐ跳ぼう",L"助走をつけてSpaceでジャンプ。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"右へ進もう",L"Dを押すか、跳ぶ前に進む向きを調整。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"左へ進もう",L"空中でAを押して進む向きを調整。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"しっかり着地すると復帰地点を記録。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"広い足場",L"助走とカメラ調整に十分な広さ。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"助走",L"走って助走ゲージをためよう。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"二段ジャンプ",L"Spaceを離してもう一度押すと、さらに高く。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"道を見極めよう",L"跳ぶ前に次の足場を確認しよう。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"憩いの島",L"ベンチの手記を読んで、次の旅へ。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,3.000f,false,false,L"消えゆく雲",L"着地すると雲が消え始める。足を止めずに。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,3.000f,false,false,L"跳躍をつなごう",L"警告を見て、雲が消える前に跳ぼう。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"見晴らしの足場",L"動く雲を見て、跳ぶタイミングを選ぼう。"},
        {CloudMotion::Sine,3.000f,8.000f,0.000f,0.000f,false,false,L"ゆっくり動く雲",L"雲が近づいてきたらジャンプ。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"着地して復帰地点を記録し、次の区間へ。"},
        {CloudMotion::Sine,3.000f,4.500f,0.000f,0.000f,false,false,L"行ったり来たり",L"光の軌道を見て、跳ぶタイミングを選ぼう。"},
        {CloudMotion::Sine,3.000f,4.500f,0.500f,0.000f,false,false,L"ずれた往復",L"雲が進路に戻ってくるのを待とう。"},
        {CloudMotion::Sine,3.000f,4.000f,0.000f,0.000f,false,false,L"リズムを保とう",L"雲が折り返す位置を見てから跳ぼう。"},
        {CloudMotion::Sine,3.000f,3.500f,0.500f,0.000f,false,false,L"ずれるリズム",L"次の雲は、今の雲とは違うリズムで動く。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"ひと息ついて、進む道を確かめよう。"},
        {CloudMotion::Sine,3.000f,3.000f,0.000f,0.000f,false,false,L"リズムの切り替え",L"横のすき間が狭くなるのを待とう。"},
        {CloudMotion::Sine,3.000f,3.000f,0.500f,0.000f,false,false,L"逆のリズム",L"踏み切る場所と着地する場所を見よう。"},
        {CloudMotion::Sine,2.600f,2.200f,0.000f,0.000f,false,false,L"速いリズム",L"遠くへ跳びたいときはShiftで加速。"},
        {CloudMotion::Sine,2.600f,2.200f,0.500f,0.000f,false,false,L"速くずれるリズム",L"タイミングを見極めて跳ぼう。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"速いリズムの区間に再挑戦できる。"},
        {CloudMotion::Sine,2.400f,2.000f,0.000f,0.000f,false,false,L"一瞬のチャンス",L"雲がジャンプの進路に近づいたら跳ぼう。"},
        {CloudMotion::Sine,2.200f,1.800f,0.500f,0.000f,false,false,L"タイミングを合わせよう",L"向きを保ち、二段ジャンプのタイミングを合わせよう。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"静かなひととき",L"少し休んで、次の区間を見てみよう。"},
        {CloudMotion::Sine,2.200f,1.800f,0.000f,0.000f,false,false,L"リズムを試そう",L"着地マーカーが着地点の目安になる。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"新しい動きの雲に備えよう。"},
        {CloudMotion::Triangle,3.000f,3.000f,0.000f,0.000f,false,false,L"折り返す雲",L"雲は軌道の両端で向きを変える。"},
        {CloudMotion::Triangle,3.000f,3.000f,0.500f,0.000f,false,false,L"ずれた折り返し",L"雲がこちらに戻ってくるのを待とう。"},
        {CloudMotion::Triangle,2.600f,2.600f,0.250f,0.000f,false,false,L"素早い折り返し",L"雲が次に進む向きも考えて跳ぼう。"},
        {CloudMotion::DoublePulse,2.400f,2.800f,0.000f,0.000f,false,false,L"二拍子",L"短く二度動くと、少し間が空く。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"時間制限のある雲へ進む前に、しっかり着地。"},
        {CloudMotion::Sine,2.400f,2.400f,0.000f,2.800f,false,false,L"動いて消える雲",L"リズムを読み、警告が終わる前に跳ぼう。"},
        {CloudMotion::Sine,2.400f,2.200f,0.500f,2.800f,false,false,L"動いて消える雲",L"着地したら、すぐに助走をつけよう。"},
        {CloudMotion::Sine,2.400f,2.200f,0.500f,2.800f,false,false,L"リズムをつなごう",L"二段ジャンプで空中の軌道を調整できる。"},
        {CloudMotion::Sine,2.400f,2.200f,0.000f,0.000f,false,false,L"逆のリズム",L"次の雲は、離れた雲と逆のリズムで動く。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"チェックポイント",L"最終区間はもうすぐ。ここでひと休み。"},
        {CloudMotion::Irregular,2.600f,2.500f,0.000f,0.000f,false,false,L"不規則なリズム",L"数えるより、雲の動きをよく見よう。"},
        {CloudMotion::Irregular,2.400f,2.200f,0.250f,0.000f,false,false,L"変わる速さ",L"雲の動きが遅くなる瞬間を見よう。"},
        {CloudMotion::Irregular,2.200f,2.000f,0.000f,0.000f,false,false,L"合図を見よう",L"ここで次の雲が現れるまで待てる。"},
        {CloudMotion::Sine,2.400f,2.400f,0.000f,0.000f,true,false,L"見え隠れする雲",L"雲が明るいときだけ着地可能。赤い縁の雲には乗れない。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"最後のチェックポイント",L"最後の区間の前に、着地して復帰地点を記録。"},
        {CloudMotion::Sine,2.200f,2.000f,0.000f,2.200f,false,false,L"急かす雲",L"消えるまでの時間が短い。警告を見逃さずに。"},
        {CloudMotion::Sine,2.400f,2.200f,0.500f,0.000f,false,true,L"色づくリズム",L"縁の色はリズムで変化する。いつでも着地可能。"},
        {CloudMotion::DoublePulse,2.400f,2.600f,0.000f,0.000f,false,false,L"二拍子のまとめ",L"動きが止まったら助走をつけよう。"},
        {CloudMotion::Irregular,2.200f,2.400f,0.000f,2.800f,false,false,L"最後の試練",L"消えるまでの時間に気をつけて、ゴールへ。"},
        {CloudMotion::Static,0.000f,0.000f,0.000f,0.000f,false,false,L"50段目のゴール",L"しっかり着地して旅を終えよう。"},
    }};
    constexpr bool isCheckpointStair(int stair) { return stair>1 && stair<STAIR_COUNT && stair%CHECKPOINT_INTERVAL==0; }
    constexpr const StepProfile& stepProfile(int stair) { return LEVEL_STEPS[stair<1?0:stair>STAIR_COUNT?STAIR_COUNT-1:stair-1]; }
    struct StairDifficulty
    {
        int lastStair;
        float distanceMin, distanceMax;
        float riseMin, riseMax;
    };
    constexpr std::array STAIR_DIFFICULTY{
        StairDifficulty{9, 24.0f, 26.0f, 2.2f, 2.8f},
        StairDifficulty{20, 28.0f, 31.0f, 3.0f, 3.6f},
        StairDifficulty{30, 33.0f, 36.0f, 3.7f, 4.3f},
        StairDifficulty{50, 33.0f, 36.0f, 3.7f, 4.3f}
    };
    constexpr StairDifficulty TRIAL_DIFFICULTY{15,24.0f,26.0f,2.2f,2.6f};
    constexpr StairDifficulty RHYTHM_DIFFICULTY{50,27.0f,30.0f,2.8f,3.2f};
    constexpr const StairDifficulty& stairDifficulty(int stair)
    {
        // Cụm học căn nhịp có khoảng nhảy dễ hơn trước khi trở lại đường chính.
        if(stair>=TRIAL_FIRST_ID+1 && stair<=TRIAL_LAST_ID+1) return TRIAL_DIFFICULTY;
        if((stair>=36 && stair<=39) || stair>=46) return RHYTHM_DIFFICULTY;
        for (const auto& stage : STAIR_DIFFICULTY)
            if (stair <= stage.lastStair) return stage;
        return STAIR_DIFFICULTY.back();
    }
    constexpr float STAIR_HEADING_LIMIT = 1.0f;
    constexpr float STAIR_HEADING_MIN = 0.45f;
    constexpr float STAIR_TURN_MAX = 1.25f;
    constexpr int STAIR_BEND_MIN_STEPS = 2;
    constexpr int STAIR_BEND_MAX_STEPS = 4;
    constexpr float STAIR_TUTORIAL_HEADING = 0.55f;
    constexpr float CLOUD_DRAW_DISTANCE = 220.0f;
    constexpr float CLOUD_CULL_RADIUS = 16.0f;
    constexpr float STEP_SIGNAL_OFFSET = 0.08f;
    constexpr float STEP_SIGNAL_FADE_START = 55.0f, STEP_SIGNAL_FADE_END = 130.0f;
    constexpr int MOTH_STAIR = 1;
    constexpr int MOTH_CLOUD_ID = MOTH_STAIR - 1;
    constexpr int MOTH_LAST_STAIR = 19;
    constexpr int MOTH_LAST_CLOUD_ID = MOTH_LAST_STAIR - 1;
    constexpr int MOTH_COUNT = 14; // Cùng miền bướm từ đầu hành trình tới mốc chuyển.
    constexpr std::array BUTTERFLY_PALETTES{0xb49aff,0x69cfff,0x77dfb2,0xff9cbd,0xffce70,0xf29d68};
    constexpr int RARE_BUTTERFLY_INTERVAL = 37;
    constexpr int RARE_BUTTERFLY_OFFSET = 17;
    constexpr float RARE_BUTTERFLY_PERIOD = 14.0f;
    constexpr float RARE_BUTTERFLY_COLOR_MIN = 0.25f;
    constexpr float BUTTERFLY_EMISSION = 0.6f;
    constexpr float RARE_BUTTERFLY_EMISSION = 0.9f;
    constexpr bool inButterflyRegion(int cloudId)
    {
        return cloudId >= MOTH_CLOUD_ID && cloudId <= MOTH_LAST_CLOUD_ID;
    }
    constexpr bool rareButterfly(int cloudId, int index)
    {
        return inButterflyRegion(cloudId) &&
            ((cloudId-MOTH_CLOUD_ID)*MOTH_COUNT+index)%RARE_BUTTERFLY_INTERVAL == RARE_BUTTERFLY_OFFSET;
    }
    constexpr float MOTH_REGION_RADIUS = 24.0f;
    constexpr float MOTH_REGION_HEIGHT = 10.0f;
    constexpr float MOTH_DRAW_DISTANCE = 70.0f;
    constexpr float MOTH_ORBIT_MIN = 4.0f;
    constexpr float MOTH_ORBIT_SPREAD = 16.0f;
    constexpr float MOTH_HEIGHT_MIN = 2.0f;
    constexpr float MOTH_HEIGHT_SPREAD = 9.0f;
    constexpr float MOTH_SPEED = 0.22f;
    constexpr float MOTH_SCALE = 15.0f;
    constexpr int MOTH_COLOR = 0xbcb4ff;
    constexpr int MOTH_TITLE_Y = 118;
    namespace Dream
    {
        constexpr std::array PALETTES{0xb7a0ee,0x8cd3df,0xa5dbbe,0xeeb1d4,0xccb9ef,0xa4c5ed};
        constexpr int SKY_TOP=0x111b37,SKY_HORIZON=0x645375,SKY_BOTTOM=0x343350;
        constexpr float SKY_BLEND=.72f,FOG_START=48,FOG_END=195;
        constexpr std::array<float,3> CLOUD_TINT{{.72f,.75f,.97f}};
        constexpr std::array<float,3> AMBIENT{{.18f,.19f,.28f}},DIFFUSE{{.50f,.57f,.76f}},FILL{{.23f,.25f,.34f}},WITCH_LIGHT{{.88f,.92f,1.0f}};
        constexpr float EMISSION=.76f,RARE_EMISSION=1.10f;
        constexpr float ORBIT_SWAY=.25f,ORBIT_SWAY_RATE=.12f,BOB_SCALE=.65f,BANK_SCALE=.55f;
        constexpr int TINT_STEPS=32,SPRITE_SIZE=64,MAX_GLOWS=144,MAX_MOTES=96,MAX_WISPS=12;
        constexpr int MOTES_PER_CLOUD=12;
        constexpr float GLOW_RADIUS=1.4f,RARE_GLOW_SCALE=1.4f,GLOW_ALPHA=.19f,PULSE_RATE=.65f;
        constexpr float MOTE_RADIUS=.14f,MOTE_ALPHA=.62f,MOTE_RISE=.035f,MOTE_HEIGHT=16;
        constexpr float DRAW_DISTANCE=90,MOTE_ORBIT=22,MOTE_MIN_Y=4;
        constexpr float WISP_WIDTH=24,WISP_HEIGHT=3.5f,WISP_ALPHA=.075f,WISP_Y=-2.5f;
    }
    constexpr int ENV_RUNE_SEGMENTS = 36;
    constexpr float GOAL_HEIGHT = 3.0f;
    constexpr float GOAL_RADIUS = 0.75f;
    constexpr int GOAL_DIVISIONS = 12;
    static_assert(CLOUD_POOL_SIZE >= STAIR_COUNT, "Bo dem phai chua du cac bac");

    namespace Ocean
    {
        constexpr bool ENABLED=true;
        constexpr int FIRST_STAIR=20,LAST_STAIR=40,ANCHORS=LAST_STAIR-FIRST_STAIR+1;
        constexpr float TRANSITION_SECONDS=1.2f,ENTRY_JUMP_START=.12f,ENTRY_JUMP_END=.85f;
        constexpr float SIDE_MARGIN=220,TOP_MARGIN=56,BOTTOM_MARGIN=8,EDGE_BLEND=18,VERTICAL_BLEND=8;
        constexpr float VOID_START=14,VOID_END=48,FOG_START=22,FOG_END=118;
        constexpr int SCHOOL_SIZE=6,SCHOOLS=6,RAYS=3,SHARKS=1,FISH_COUNT=SCHOOL_SIZE*SCHOOLS+RAYS+SHARKS,POSE_PHASES=4;
        constexpr int SHARK_SPECIES=3;
        // Thân khổng lồ ở cao hơn đường nhảy, giữ rõ dáng khi nhìn xa ngang sườn.
        constexpr float SHARK_LENGTH=360,SHARK_DISTANCE=390,SHARK_HEIGHT=95;
        constexpr float SHARK_ROAM_RADIUS_MIN=65,SHARK_ROAM_RADIUS_MAX=115,SHARK_HEIGHT_VARIATION=8,SHARK_WAYPOINT_SECONDS=18,SHARK_MAX_PITCH=.04f;
        constexpr unsigned SHARK_RANDOM_SEED=7319u;
        constexpr float SHARK_FOG_START=35,SHARK_FOG_END=380;
        constexpr int DUST_COUNT=240,ANIMATION_FPS=240,POSE_HZ=30;
        constexpr int BUBBLE_COUNT=80,BUBBLE_TEXTURE_SIZE=64;
        constexpr float BUBBLE_RADIUS=.20f,BUBBLE_RADIUS_VARIATION=.42f,BUBBLE_DISTANCE=95;
        constexpr float BUBBLE_BOTTOM=12,BUBBLE_HEIGHT=43,BUBBLE_RISE=1.4f,BUBBLE_RISE_VARIATION=.9f;
        constexpr float BUBBLE_SIDE=9,BUBBLE_SIDE_VARIATION=19,BUBBLE_DEPTH=8,BUBBLE_SWAY=1.4f,BUBBLE_SWAY_RATE=.65f;
        constexpr float BUBBLE_ALPHA_DAY=.85f,BUBBLE_ALPHA_NIGHT=.80f;
        constexpr float MOON_MIN_HEIGHT=.22f,MOON_SHAFT_STRENGTH=2.4f;
        constexpr float FISH_DISTANCE=125,DUST_DISTANCE=94,DUST_SIZE=.12f,DUST_SIZE_VARIATION=.20f,DUST_RISE=.0015f;
        constexpr float SWIM_RATE=.22f,SCHOOL_SIDE=19,RAY_SIDE=28,SCHOOL_FORWARD=12;
        constexpr float SCHOOL_RADIUS=6,SCHOOL_DEPTH_RADIUS=12,RAY_RADIUS=11,RAY_DEPTH_RADIUS=18;
        constexpr float SCHOOL_HEIGHT=5.5f,RAY_HEIGHT=11,HEIGHT_WAVE=3,HEIGHT_RATE=.63f;
        constexpr float GROUP_PHASE=1.71f,MEMBER_PHASE=2.4f,MEMBER_WIDTH=3.6f,MEMBER_TRAIL=3,MEMBER_HEIGHT=.8f;
        constexpr float ROLL=.08f,FISH_ALPHA_START=.02f,SEA_HIDE_AMOUNT=.98f,VEIL_DAY=.035f,VEIL_NIGHT=.07f;
        constexpr std::array<float,4> MODEL_LENGTH{{2.5f,2.4f,7.f,SHARK_LENGTH}};
        constexpr std::array<float,4> ANIMATION_SPEED{{1,1,1,.30f}};
        constexpr std::array<const wchar_t*,4> MODELS{{L"assets/models/ocean/clownfish-base.mv1",L"assets/models/ocean/cardinalfish-base.mv1",L"assets/models/ocean/stingray-base.mv1",L"assets/models/ocean/reef-shark-base.mv1"}};
        constexpr const wchar_t* SHADER=L"assets/shaders/ocean.pso";
        constexpr const wchar_t* VEIL_SHADER=L"assets/shaders/ocean_veil.pso";
        constexpr int CONSTANT_SLOT=7;
        constexpr std::array<float,3> DAY_FOG{{.045f,.24f,.31f}},NIGHT_FOG{{.012f,.052f,.105f}};
        constexpr float DAY_AMBIENT=.48f,NIGHT_AMBIENT=.28f,CAUSTIC_DAY=.15f,CAUSTIC_NIGHT=.045f;
        constexpr float NIGHT_DIFFUSE=.42f;
    }

    namespace OceanSound
    {
        constexpr std::array<const wchar_t*, 2> FILES{{
            L"assets/sounds/ocean/underwater-bed.wav", L"assets/sounds/ocean/bubble-stream.wav"}};
        constexpr std::array<float, 2> VOLUMES{{130, 95}};
        constexpr std::array<float, 2> DEPTH_ATTENUATION{{0.25f, 0.70f}};
        constexpr float FADE_SECONDS = 0.85f;
    }

    // ===== Camera =====
    namespace ButterflySound
    {
        constexpr std::array<const wchar_t*, 2> FILES{{
            L"assets/sounds/butterfly/meadow-wind.wav", L"assets/sounds/butterfly/fairy-garden-elevenlabs.wav"}};
        constexpr std::array<float, 2> VOLUMES{{44, 160}};
        constexpr float FADE_SECONDS = 0.85f;
    }

    namespace GameplaySound
    {
        constexpr std::array<const wchar_t*, 3> FILES{{
            L"assets/sounds/gameplay/jump.wav", L"assets/sounds/gameplay/double-jump.wav", L"assets/sounds/gameplay/cloud-land.wav"}};
        constexpr std::array<float, 3> VOLUMES{{148, 134, 156}};
        constexpr float WATER_ATTENUATION = 0.25f;
    }

    constexpr float FULL_TURN = 6.2831853f;
    constexpr float CAMERA_DISTANCE = 14.0f;
    constexpr float CAMERA_LOOK_Y = 2.1f;
    constexpr float CAMERA_LOOK_AHEAD = 2.6f;
    constexpr float CAMERA_START_PITCH = 0.22f;
    constexpr float CAMERA_MIN_PITCH = -1.30f;
    constexpr float CAMERA_MAX_PITCH = 1.25f;
    constexpr float CAMERA_MOUSE_SENSITIVITY = 0.0035f;
    constexpr float CAMERA_FOLLOW_RATE = 18.0f;
    constexpr float CAMERA_VERTICAL_FOLLOW_RATE = 9.0f;
    constexpr float CAMERA_FOV_DEG = 70.0f;
    constexpr float CAMERA_NEAR = 0.1f;
    constexpr float CAMERA_FAR = 400.0f;
    // Lúc thua camera không được xuống sát hay dưới mặt biển, nếu không sẽ thấy mặt dưới của biển.
    constexpr float CAMERA_MIN_ABOVE_SEA = 2.0f;

    // ===== Môi trường =====
    constexpr int BG_COLOR = 0x2b3a7a;
    constexpr int FOG_COLOR = 0x2b3a7a;
    constexpr float FOG_START = 155.0f;
    constexpr float FOG_END = 380.0f;
    // Trời dùng giờ mô phỏng: mở đầu hoàng hôn, lên cao dần sang đêm.
    constexpr const wchar_t* SKY_SHADER_PATH = L"assets/shaders/sky.pso";
    constexpr const wchar_t* CLOUD_VERTEX_SHADER_PATH = L"assets/shaders/cloud.vso";
    constexpr const wchar_t* CLOUD_PIXEL_SHADER_PATH = L"assets/shaders/cloud.pso";
    constexpr const wchar_t* SEA_VERTEX_SHADER_PATH = L"assets/shaders/sea.vso";
    constexpr const wchar_t* SEA_PIXEL_SHADER_PATH = L"assets/shaders/sea.pso";
    constexpr int SEA_SHADER_CONSTANT_SLOT = 5;
    constexpr int CLOUD_SHADER_CONSTANT_SLOT = 6;
    constexpr std::array<float,4> CLOUD_SHADER_CROWN{0.995f,0.998f,1.0f,1};
    constexpr std::array<float,4> CLOUD_SHADER_UNDERSIDE{0.62f,0.74f,0.93f,1};
    constexpr std::array<float,4> CLOUD_SHADER_SHAPE{-4.8f,2.4f,0.45f,0.18f};
    constexpr std::array<float,4> CLOUD_SHADER_NIGHT_TINT{0.58f,0.68f,0.92f,1};
    constexpr int SKY_CONSTANT_SLOT = 4;
    constexpr float SKY_START_HOUR = 17.25f;
    constexpr float SKY_HOURS_PER_SECOND = 0.008f;
    constexpr float SKY_CLIMB_HOURS = 1.2f;
    constexpr float SKY_SUMMIT_HEIGHT = 140.0f;
    constexpr float SKY_ALTITUDE_SCALE = 12.0f;
    constexpr float SKY_CLOUD_COVERAGE = 0.48f;
    constexpr float SKY_NIGHT_CLOUD_COVERAGE = 0.0f;
    constexpr float SKY_GALAXY_INTENSITY = 0.85f;
    // Trong vòm: RADIUS chỉnh độ rộng dải, AXIS_RATIO chỉnh độ rải hạt quanh dải.
    constexpr float SKY_GALAXY_RADIUS = 1.05f;
    constexpr float SKY_GALAXY_AXIS_RATIO = 0.20f;
    constexpr float SKY_GALAXY_DIRECTION_X = 0.0f;
    constexpr float SKY_GALAXY_DIRECTION_Y = 0.139173f;
    constexpr float SKY_GALAXY_DIRECTION_Z = 0.990268f;
    constexpr float SKY_GALAXY_TILT = 0.14f;
    constexpr int SKY_GALAXY_PARTICLES = 2000;
    constexpr unsigned SKY_GALAXY_SEED = 7319;
    constexpr int SKY_NOISE_SIZE = 256;
    constexpr int SKY_NOISE_Z_OFFSET_X = 37;
    constexpr int SKY_NOISE_Z_OFFSET_Y = 17;
    constexpr float SKY_DOME_NEAR_RADIUS = 90.0f;
    constexpr float SKY_DOME_MID_RADIUS = 170.0f;
    constexpr float SKY_DOME_FAR_RADIUS = 280.0f;
    constexpr float SKY_DOME_BAND_FRACTION = 0.78f;
    constexpr float SKY_DOME_BAND_LIFT = 0.08f;
    constexpr float SKY_DOME_RIPPLE_RATIO = 0.15f;
    constexpr float SKY_DOME_BAND_WIDTH_RATIO = 0.35f;
    constexpr float SKY_GALAXY_ROTATION_RATE = 0.09f;
    constexpr float SKY_GALAXY_DUST_ROTATION_RATIO = 0.35f;
    constexpr float SKY_GALAXY_PARTICLE_SIZE = 0.65f;
    constexpr float SKY_GALAXY_PARTICLE_ALPHA = 0.22f;
    constexpr int SKY_GALAXY_COLOR_INSIDE = 0xffd5aa;
    constexpr int SKY_GALAXY_COLOR_OUTSIDE = 0x91baff;
    constexpr float SKY_WIND_X = 0.012f;
    constexpr float SKY_WIND_Z = 0.004f;
    constexpr float SKY_SUN_AZIMUTH = 2.85f;
    constexpr float SKY_RAINBOW_STRENGTH = 0.18f;
    struct SkyKeyframe { float hour; int top, horizon, bottom, sun; };
    constexpr std::array SKY_KEYFRAMES{
        SkyKeyframe{0,0x030612,0x0b1328,0x040710,0x5c7299},
        SkyKeyframe{5,0x0e1936,0x3f2d4d,0x0d101f,0xff8a57},
        SkyKeyframe{6.5f,0x285699,0xf7a268,0x473640,0xffd28a},
        SkyKeyframe{9,0x1d6cd1,0x98cef5,0x5d7d96,0xfff4d6},
        SkyKeyframe{12,0x1258bf,0x88c7f7,0x6d8fa8,0xfffbe8},
        SkyKeyframe{16,0x1f64c2,0xa3cff0,0x667f94,0xfff0c4},
        SkyKeyframe{18,0x213166,0xf27a46,0x3b2630,0xff9b4d},
        SkyKeyframe{19.5f,0x0a122b,0x332642,0x0b0e1a,0x8c566e},
        SkyKeyframe{24,0x030612,0x0b1328,0x040710,0x5c7299}
    };
    constexpr int SEA_COLOR = 0x1d355c;
    constexpr float SEA_HALF_SIZE = 1800.0f;
    constexpr float SEA_HAZE_DENSITY = 0.0025f;
    constexpr float SEA_WAVE_AMPLITUDE = 0.025f;
    constexpr std::array<float,3> SEA_DAY_COLOR{0.12f,0.24f,0.40f};
    constexpr std::array<float,3> SEA_SUNSET_COLOR{0.19f,0.20f,0.35f};
    constexpr std::array<float,3> SEA_NIGHT_COLOR{0.05f,0.09f,0.18f};
    // Cảnh mẫu bên đường: bố trí theo bậc, dùng chung mesh tạo lúc khởi tạo.
    struct EnvironmentSite { int cloudId; float side; float scale; };
    constexpr std::array ENVIRONMENT_SITES{
        EnvironmentSite{3,-1.0f,0.8f}, EnvironmentSite{9,1.0f,1.05f},
        EnvironmentSite{13,-1.0f,1.0f}, EnvironmentSite{17,1.0f,0.9f},
        EnvironmentSite{19,-1.0f,1.1f}
    };
    constexpr float ENV_SIDE_DISTANCE = 48.0f;
    constexpr float ENV_PLACEMENT_STEP = 8.0f;
    constexpr int ENV_PLACEMENT_ATTEMPTS = 7;
    constexpr float ENV_PATH_MARGIN = 28.0f;
    constexpr float ENV_SCENERY_MARGIN = 22.0f;
    constexpr float ENV_FORWARD_OFFSET = 22.0f;
    constexpr float ENV_HEIGHT_OFFSET = -3.0f;
    constexpr float ENV_DRAW_DISTANCE = 190.0f;
    constexpr float ENV_BOB_HEIGHT = 0.65f;
    constexpr float ENV_BOB_SPEED = 0.5f;
    constexpr int ENV_ISLAND_SEGMENTS = 13;
    constexpr float ENV_ISLAND_RADIUS = 14.0f;
    constexpr float ENV_ISLAND_DEPTH_RATIO = 0.78f;
    constexpr float ENV_ISLAND_DROP = 17.0f;
    constexpr int ENV_SOIL_COLOR = 0x657095;
    constexpr int ENV_GRASS_COLOR = 0x659e9a;
    constexpr int ENV_STONE_COLOR = 0xb4b3cd;
    constexpr int ENV_WOOD_COLOR = 0x685873;
    constexpr int ENV_CRYSTAL_COLOR = 0x9cf5e6;
    constexpr int ENV_RUNE_COLOR = 0x8ac7f0;
    constexpr int ENV_BRANCH_SIDES = 7;
    constexpr float ENV_ARCH_X = -4.0f;
    constexpr float ENV_ARCH_Z = 1.5f;
    constexpr float ENV_ARCH_HEIGHT = 5.2f;
    constexpr float ENV_ARCH_INNER_RADIUS = 2.7f;
    constexpr float ENV_ARCH_OUTER_RADIUS = 3.8f;
    constexpr float ENV_ARCH_HALF_DEPTH = 0.65f;
    constexpr int ENV_ARCH_SEGMENTS = 9;
    constexpr float ENV_RUNE_SPEED = 0.18f;
    constexpr int ENV_SPARK_COUNT = 32;
    constexpr int ENV_SPARK_SEGMENTS = 6;
    constexpr float ENV_SPARK_RADIUS = 0.14f;
    constexpr float ENV_SPARK_RISE_SPEED = 0.55f;
    constexpr float ENV_SPARK_HEIGHT = 13.0f;
    constexpr float ENV_CANOPY_HALO_SCALE = 1.35f;
    constexpr int ENV_CANOPY_HALO_ALPHA = 30;
    struct EnvironmentCanopy { float x,y,z,rx,ry,rz; int color; };
    constexpr std::array ENV_CANOPIES{
        EnvironmentCanopy{4.2f,9.0f,-2.0f,3.1f,2.0f,2.7f,0x91e8d7},
        EnvironmentCanopy{1.7f,7.7f,-2.4f,2.5f,1.6f,2.1f,0xa8c7f4},
        EnvironmentCanopy{6.6f,7.7f,-0.8f,2.8f,1.7f,2.4f,0xc0b2f0},
        EnvironmentCanopy{4.9f,7.3f,-4.5f,2.5f,1.6f,2.1f,0x7cdecf},
        EnvironmentCanopy{4.0f,10.6f,-2.3f,2.0f,1.2f,1.8f,0xc5f4dc}
    };

    // Màu RGB dạng số thực 0..1 cho đèn và vật liệu.
    struct RgbF
    {
        float r;
        float g;
        float b;
    };

    // Hướng ánh trăng: từ (-30, 60, 20) chiếu về gốc tọa độ.
    constexpr float LIGHT_DIR_X = 30.0f;
    constexpr float LIGHT_DIR_Y = -60.0f;
    constexpr float LIGHT_DIR_Z = -20.0f;
    // Ánh trăng hơi xanh, không quá gắt để mây trắng không bị cháy sáng.
    constexpr RgbF LIGHT_DIFFUSE{ 0.75f, 0.78f, 0.88f };
    // Đèn phụ chiếu từ phía camera, thay cho phần ánh sáng trời của HemisphereLight.
    constexpr float FILL_LIGHT_DIR_X = 0.2f;
    constexpr float FILL_LIGHT_DIR_Y = -0.4f;
    constexpr float FILL_LIGHT_DIR_Z = 1.0f;
    constexpr RgbF FILL_LIGHT_DIFFUSE{ 0.55f, 0.6f, 0.8f };
    // Ambient của DxLib làm mọi thứ xám đều nên giữ thấp.
    constexpr RgbF GLOBAL_AMBIENT{ 0.12f, 0.13f, 0.18f };

    // ===== Mô hình phù thủy =====
    constexpr const wchar_t* WITCH_MODEL_PATH = L"assets/models/witch_inplace.x";
    constexpr std::array MODEL_TEXTURE_PATHS{
        L"assets/models/witch_diffuse.png",
        L"assets/models/clouds_v2/cv2_white.png", L"assets/models/clouds_v2/cv2_noctilucent.png",
        L"assets/models/clouds_v2/cv2_cirrus_alpha.png", L"assets/models/clouds_v2/cv2_grey.png",
        L"assets/models/clouds_v2/cv2_virga_alpha.png"
    };
    constexpr float WITCH_ANIMATION_FPS = 30.0f;
    // Bướm chỉ trang trí, dùng thời gian mô phỏng để dừng cùng màn chơi.
    constexpr const wchar_t* BUTTERFLY_MODEL_PATH = L"assets/models/butterfly/butterfly.mv1";
    constexpr int BUTTERFLIES_PER_CLOUD = 2;
    constexpr int BUTTERFLY_FLY_CLIP = 1;
    constexpr float BUTTERFLY_ANIMATION_FPS = 240.0f;
    constexpr float BUTTERFLY_SCALE = 12.0f;
    constexpr float BUTTERFLY_ORBIT_RADIUS = 5.0f;
    constexpr float BUTTERFLY_ORBIT_VARIATION = 1.5f;
    constexpr float BUTTERFLY_ORBIT_DEPTH = 0.72f;
    constexpr float BUTTERFLY_ORBIT_SPEED = 0.65f;
    constexpr float BUTTERFLY_HEIGHT = 3.0f;
    constexpr float BUTTERFLY_HEIGHT_VARIATION = 0.6f;
    constexpr float BUTTERFLY_BOB = 0.4f;
    constexpr float BUTTERFLY_BOB_RATE = 2.3f;
    constexpr float BUTTERFLY_BANK = 0.18f;
    constexpr float BUTTERFLY_PHASE = 1.73f;
    constexpr float BUTTERFLY_DRAW_DISTANCE = 75.0f;
    constexpr float BUTTERFLY_CULL_RADIUS = 8.0f;
    constexpr int JUMP_GUIDE_X = 18;
    constexpr int JUMP_GUIDE_BOTTOM = 170;
    constexpr int JUMP_GUIDE_LINE_HEIGHT = 26;
    constexpr int JUMP_GUIDE_BAR_WIDTH = 160;
    constexpr int JUMP_GUIDE_BAR_HEIGHT = 6;
    constexpr int JUMP_GUIDE_SAFE_COLOR = 0x87efad;
    constexpr float WITCH_JUMP_TAKEOFF_FRAME = 7.0f;
    constexpr float WITCH_LAND_CONTACT_FRAME = 3.0f;
    // Cho phép khung khom người phát khi còn đứng trên mây.
    constexpr float JUMP_WINDUP = 0.065f;
    constexpr float WITCH_JUMP_TIME = 0.36f;
    constexpr float WITCH_LAND_TIME = 0.45f;
    constexpr float WITCH_BOUNCE_TIME = 0.25f;
    constexpr float WITCH_RUN_CYCLES_PER_SECOND = 2.8f;
    constexpr float WITCH_RUN_HIP_SWING = 0.52f;
    constexpr float WITCH_RUN_KNEE_BEND = 0.68f;
    constexpr float WITCH_TOON_OUTLINE_PIXELS = 0.0f;
    constexpr int WITCH_TOON_RAMP_SIZE=64;
    constexpr std::array<float,3> WITCH_TOON_RAMP_SHADES{0.72f,0.93f,1.0f};
    constexpr std::array<float,2> WITCH_TOON_RAMP_BANDS{0.28f,0.64f};
    constexpr std::array<float,4> WITCH_TOON_OUTLINE_COLOR{0.035f,0.025f,0.07f,1};
    constexpr std::array<float,4> WITCH_TOON_AMBIENT{0.56f,0.55f,0.62f,1};
    constexpr std::array<float,4> WITCH_TOON_EMISSION{0.28f,0.26f,0.32f,1};
    constexpr std::array<float,4> WITCH_TOON_DAY_LIGHT{0.96f,0.95f,1.0f,1};
    constexpr std::array<float,4> WITCH_TOON_NIGHT_LIGHT{0.62f,0.72f,0.96f,1};
    constexpr int WITCH_SHADOW_RINGS=5, WITCH_SHADOW_SEGMENTS=32;
    constexpr float WITCH_SHADOW_RADIUS_X=1.05f, WITCH_SHADOW_RADIUS_Z=1.45f;
    constexpr float WITCH_SHADOW_MAX_HEIGHT=16.0f, WITCH_SHADOW_HEIGHT_GROWTH=0.045f;
    constexpr float WITCH_SHADOW_SURFACE_OFFSET=0.035f;
    constexpr float WITCH_SHADOW_DAY_ALPHA=0.22f, WITCH_SHADOW_NIGHT_ALPHA=0.15f;
    constexpr float WITCH_SHADOW_SOFTNESS=2.4f;
    constexpr int WITCH_SHADOW_COLOR=0x161526;
    constexpr int SHADOW_MAP_SIZE=2048;
    constexpr int SHADOW_MAP_FALLBACK_SIZE=1024;
    constexpr float SHADOW_MAP_RANGE_XZ=15.0f, SHADOW_MAP_MIN_Y=-14.0f, SHADOW_MAP_MAX_Y=22.0f;
    constexpr float SHADOW_MAP_ADJUST_DEPTH=0.0007f;
    constexpr int WITCH_SILHOUETTE_SHADOW_SIZE=1024;
    constexpr float WITCH_SILHOUETTE_ORTHO_SIZE=12.5f;
    constexpr float WITCH_SILHOUETTE_DAY_STRENGTH=0.68f, WITCH_SILHOUETTE_NIGHT_STRENGTH=0.40f;

    namespace Opening
    {
        constexpr const wchar_t* LOGO_IMAGE_PATH = L"assets/images/branding/4crown-studio-light.png";
        constexpr const wchar_t* GAME_TITLE_IMAGE_PATH = L"assets/images/branding/mahoutsukai-no-himitsu-light.png";
        constexpr int GAME_TITLE_FONT_SIZE=64;
        constexpr int TITLE_NAME_Y=215;
        constexpr int INTRO_ART_X=440,INTRO_ART_Y=60,INTRO_ART_W=400,INTRO_ART_H=600;
        constexpr int STUDIO_ART_X=160,STUDIO_ART_Y=120,STUDIO_ART_W=960,STUDIO_ART_H=480;
        constexpr float LOGO_SECONDS = 3.6f;
        constexpr float GAME_TITLE_SECONDS = 2.9f;
        constexpr float VEIL_OUT_SECONDS = 0.35f;
        constexpr float VEIL_IN_SECONDS = 0.55f;
        constexpr float SKIP_GUARD_SECONDS = 0.30f;
        constexpr int BTN_X = 510, BTN_W = 260, MENU_ITEMS = 3;
        constexpr int START_BTN_Y = 405, START_BTN_H = 53;
        constexpr int QUIT_BTN_Y = 469, QUIT_BTN_H = 44;
        constexpr int MOTION_BTN_Y = 536, MOTION_BTN_H = 34;
    }

    // ===== Dấu điểm đáp =====
    // Bao phủ cả cú rơi từ mây cao nhất tới biển.
    constexpr int LANDING_PREDICT_MAX_STEPS = 360;
    constexpr float LANDING_MARKER_RADIUS = 0.72f;
    // Cũng là kích thước mảng đỉnh trên stack trong Render.
    constexpr int LANDING_MARKER_SEG = 24;
    static_assert(LANDING_MARKER_SEG >= 3, "Hình tròn cần ít nhất 3 cạnh");
    constexpr float LANDING_MARKER_Y_OFFSET = 0.05f;  // nhấc lên khỏi mặt mây để không z-fight
    constexpr int LANDING_MARKER_COLOR = 0xffd23f;
    constexpr int LANDING_MARKER_ALPHA = 150;

    // ===== Trạng thái =====
    constexpr int RESTART_DELAY_TICKS = 48; // 0,8 giây ở 60 Hz

    // ===== Font và HUD =====
    constexpr const wchar_t* FONT_DIR = L"assets/fonts/";
    constexpr const wchar_t* GAME_LANGUAGE = L"ja-JP";
    constexpr const wchar_t* FONT_FACE = L"Zen Maru Gothic";
    constexpr const wchar_t* STUDIO_FONT_FACE = L"Be Vietnam Pro";
    // Font Nhật đóng gói là lựa chọn chính; chỉ dự phòng bằng font hệ thống.
    constexpr const wchar_t* FONT_FALLBACK_1 = L"Yu Gothic UI";
    constexpr const wchar_t* FONT_FALLBACK_2 = L"Meiryo";
    constexpr int FONT_SIZE_HUD = 18;
    constexpr int FONT_SIZE_MSG = 28;
    constexpr int FONT_SIZE_MSG_SMALL = 16;
    constexpr int READY_HINT_CENTER_Y = 635;
}

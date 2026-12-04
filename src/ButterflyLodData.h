#pragma once

// Sinh từ butterfly-base.glb bằng assets/models/butterfly/bake_lod.py.
#include "DxLib.h"
#include <array>

namespace ButterflyLodData
{
    constexpr int TILE_SIZE=64, COLUMNS=3, ROWS=2;
    struct Panel { const wchar_t* frame; std::array<VECTOR,4> corners; };
    constexpr std::array panels{
        Panel{L"N13_LeftForeWing", {
            VECTOR{0.001340507f, 0.071778054f, -0.012803619f},
            VECTOR{0.000730584f, 0.071778054f, 0.024774588f},
            VECTOR{0.001437349f, 0.017934655f, 0.024774588f},
            VECTOR{0.002047272f, 0.017934655f, -0.012803619f}
        }},
        Panel{L"N14_LeftHindWing", {
            VECTOR{0.002955493f, 0.040603831f, -0.008112915f},
            VECTOR{0.000791570f, 0.040603831f, 0.032409852f},
            VECTOR{0.002172740f, 0.009335397f, 0.032409852f},
            VECTOR{0.004336664f, 0.009335397f, -0.008112915f}
        }},
        Panel{L"N15_RightForeWing", {
            VECTOR{-0.001340507f, 0.071778054f, -0.012803619f},
            VECTOR{-0.000730584f, 0.071778054f, 0.024774588f},
            VECTOR{-0.001437349f, 0.017934655f, 0.024774588f},
            VECTOR{-0.002047272f, 0.017934655f, -0.012803619f}
        }},
        Panel{L"N16_RightHindWing", {
            VECTOR{-0.002955493f, 0.040603831f, -0.008112915f},
            VECTOR{-0.000791570f, 0.040603831f, 0.032409852f},
            VECTOR{-0.002172740f, 0.009335397f, 0.032409852f},
            VECTOR{-0.004336664f, 0.009335397f, -0.008112915f}
        }},
        Panel{L"N3_Hips", {
            VECTOR{0.000029313f, 0.026045343f, -0.023268421f},
            VECTOR{0.000029313f, 0.026045343f, 0.024755964f},
            VECTOR{0.000029313f, 0.004451895f, 0.024755964f},
            VECTOR{0.000029313f, 0.004451895f, -0.023268421f}
        }},
        Panel{L"N3_Hips", {
            VECTOR{0.005889122f, 0.016342369f, -0.023268421f},
            VECTOR{0.005889122f, 0.016342369f, 0.024755964f},
            VECTOR{-0.005889122f, 0.016342369f, 0.024755964f},
            VECTOR{-0.005889122f, 0.016342369f, -0.023268421f}
        }}
    };
}

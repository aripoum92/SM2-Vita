// Boutons de la Vita vers ceux des écrans.
#pragma once
#include "../../core/ecrans.hpp"
#include <psp2/ctrl.h>

namespace sm2 {

inline Entrees entrees(const SceCtrlData& m) {
    auto manche = [](unsigned char v) { const float x = (int(v) - 128) / 127.f; return x > 0.2f ? (x - 0.2f) / 0.8f : x < -0.2f ? (x + 0.2f) / 0.8f : 0.f; };
    static const struct { unsigned vita; uint32_t ici; } TABLE[] = {
        {SCE_CTRL_UP, B_HAUT}, {SCE_CTRL_DOWN, B_BAS}, {SCE_CTRL_LEFT, B_GAUCHE}, {SCE_CTRL_RIGHT, B_DROITE}, {SCE_CTRL_CROSS, B_VALIDER}, {SCE_CTRL_CIRCLE, B_RETOUR},
        {SCE_CTRL_START, B_START}, {SCE_CTRL_LTRIGGER, B_L}, {SCE_CTRL_RTRIGGER, B_R}, {SCE_CTRL_SQUARE, B_CARRE}, {SCE_CTRL_TRIANGLE, B_TRIANGLE}, {SCE_CTRL_SELECT, B_SELECT}};
    Entrees e;
    for (const auto& b : TABLE) if (m.buttons & b.vita) e.boutons |= b.ici;
    e.x = manche(m.lx); e.y = -manche(m.ly); e.zoom = -manche(m.ry);
    return e;
}

}  // namespace sm2

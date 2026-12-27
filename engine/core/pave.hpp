// Le pavé tactile arrière : un double appui bref, à gauche ou à droite. Les doigts qui tiennent la console y traînent sans rien déclencher.
#pragma once
#include <cmath>
#include <map>

namespace sm2 {

class Pave {
public:
    struct Doigt { int numero; float x, y; };            // x de 0 (gauche) à 1 (droite), vu de face
    // À chaque image : les doigts posés et l'heure en secondes. Rend -1, 0 (double appui à gauche) ou 1 (à droite).
    int lire(const Doigt* d, int n, double t) {
        for (int i = 0; i < n; i++) {
            auto p = poses_.find(d[i].numero);
            if (p == poses_.end()) poses_[d[i].numero] = {d[i].x, d[i].y, t, true, t};
            else { p->second.vu = t; if (std::fabs(d[i].x - p->second.x) + std::fabs(d[i].y - p->second.y) > 0.12f) p->second.bref = false; }      // il glisse
        }
        int fait = -1;
        for (auto p = poses_.begin(); p != poses_.end();) {
            if (p->second.vu == t) { ++p; continue; }
            const int cote = p->second.x < 0.5f ? 0 : 1;
            if (p->second.bref && t - p->second.debut < 0.28) {
                if (t - dernier_[cote] < 0.45) { fait = cote; dernier_[cote] = -9; } else dernier_[cote] = t;
            }
            p = poses_.erase(p);
        }
        return fait;
    }

private:
    struct Pose { float x, y; double debut; bool bref; double vu; };
    std::map<int, Pose> poses_;
    double dernier_[2] = {-9, -9};
};

}  // namespace sm2

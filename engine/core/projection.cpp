#include "projection.hpp"

namespace sm2 {

bool Projection::etape(Archive& a) {
    if (etat() != DEMANDE) return false;
    const Lumiere& l = demande_.lumiere;
    // La scène est cherchée dans le paquet de la mission, puis dans ceux de ses voisins qui portent son numéro, puis dans les communs.
    std::vector<std::string> ou{demande_.paquet};
    const size_t o = demande_.paquet.find("STORY_");
    if (o != std::string::npos) {
        const std::string n = demande_.paquet.substr(o);
        for (const std::string& x : a.noms()) if (x != demande_.paquet && x.find(n) != std::string::npos) ou.push_back(x);
    }
    for (const char* x : {"GAME", "CITY", "CITY_EXTRA_J", "CITY_EXTRA_B"}) ou.push_back(x);
    std::vector<std::shared_ptr<const Paquet>> paquets;
    std::vector<const Paquet*> l_;
    for (const std::string& x : ou) {
        auto p = a.existe(x) ? a.partage(x) : nullptr;
        if (!p) continue;
        l_.push_back(p.get());
        paquets.push_back(std::move(p));
    }
    if (!lire_scene(l_, demande_.plans, scene_)) { etat_.store(ECHEC, std::memory_order_release); return true; }
    troupe_.clear();
    places_.clear();
    for (const Scene::Role& r : scene_.roles) {
        const auto i = demande_.qui.find(r.nom);
        const std::string sien = majuscules(r.squelette->nom), dit = i != demande_.qui.end() ? i->second : sien, modele = dit.substr(0, dit.find('#'));
        const int variante = dit.size() > modele.size() ? std::atoi(dit.c_str() + modele.size() + 1) : 0;
        Acteur x;
        if (modele.empty()) { troupe_.push_back(std::move(x)); continue; }
        std::vector<std::string> chez = ou;
        chez.push_back(modele);
        for (const std::string& m : {modele, sien}) {                // « BLACK_CAT_PACK » ; « XE01_ELEVDOOR » est une pièce de XE01, « ENT_A04I01_... » de A04I01
            chez.push_back(m + "_PACK");
            const size_t i = m.compare(0, 4, "ENT_") ? 0 : 4, f = m.find('_', i);
            if (f != std::string::npos) chez.push_back(m.substr(i, f - i));
        }
        for (const std::string& m : {modele, sien})
            for (const std::string& p : chez) {
                if (x.corps || !a.existe(p)) continue;
                // Un figurant garde son modèle ailleurs que le squelette de la scène : on lui prête celui-ci.
                for (const Squelette* donne : {static_cast<const Squelette*>(nullptr), r.squelette.get()}) {
                    if (x.corps) break;
                    x.corps.reset(new Personnage);
                    if (!x.corps->charger(a, p, m, r.squelette->nom, donne) || x.corps->squelette.repos.size() != r.squelette->repos.size()) x.corps.reset();
                }
            }
        if (x.corps && modele == "SPIDERMAN") x.corps->vetir(tenue.load());
        if (x.corps && variante) static_cast<Corps&>(*x.corps) = x.corps->nouveau_corps(0, variante % std::max(1, x.corps->variantes()));
        if (!x.corps) {
            x.objet.reset(new Marionnette);
            bool la = false;
            for (const std::string& m : {modele, sien}) la = la || x.objet->charger(l_, m, r.squelette, l);
            for (size_t k = ou.size(); k < chez.size() && !la; k++) {        // un objet rangé avec sa salle
                const auto p = a.existe(chez[k]) ? a.partage(chez[k]) : nullptr;
                if (!p) continue;
                const std::vector<const Paquet*> seul{p.get()};
                for (const std::string& m : {modele, sien}) la = la || x.objet->charger(seul, m, r.squelette, l);
            }
            if (!la) x.objet.reset();
        }
        troupe_.push_back(std::move(x));
    }
    trajet_.clear();
    for (float t = 0; t < scene_.duree; t += PAS_TRAJET) if (scene_.a(t, ici_)) trajet_.push_back(ici_.vision.oeil);
    t_ = 0;
    scene_.a(0, ici_);
    depart_ = ici_.vision.oeil;
    etat_.store(PRETE, std::memory_order_release);
    return true;
}

bool Projection::avancer(float dt, const Lumiere& l) {
    if (etat() != PRETE) return false;
    scene_.preparer(t_);
    if (!scene_.a(t_, ici_) || ici_.fini) return false;
    t_ += dt;
    montres_ = 0;
    for (Acteur& x : troupe_) x.present = false;
    for (const Scene::Pose& p : ici_.poses) {
        if (!p.present || size_t(p.role) >= troupe_.size()) continue;
        Acteur& x = troupe_[size_t(p.role)];
        if (x.corps) {
            x.corps->habiller(p.trame.data(), p.place, l);
            const V3 av{p.place.m[2][0], 0, p.place.m[2][2]};
            places_[p.role] = {majuscules(scene_.roles[size_t(p.role)].nom), {p.place.m[3][0], p.place.m[3][1], p.place.m[3][2]}, scal(av, av) > 0.01f ? unite(av) : V3{0, 0, 1}};
        }
        else if (x.objet) x.objet->placer(p.trame.data(), p.place);
        else continue;
        x.present = true;
        montres_++;
    }
    return true;
}

void Projection::arreter() {
    const int e = etat();
    if (e != PRETE && e != ECHEC) return;                     // le fil de chargement travaille encore dessus
    scene_ = Scene();
    ici_ = Scene::Instant();
    troupe_.clear();
    demande_ = Demande();
    etat_.store(LIBRE, std::memory_order_release);
}

}  // namespace sm2

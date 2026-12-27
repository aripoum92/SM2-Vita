// Scènes du moteur du jeu, sur des données fabriquées : deux squelettes sans os, deux plans de deux morceaux de trois images.
namespace scenes_ {
static void aligner16(Octets& o) { o.resize((o.size() + 15) & ~size_t(15)); }

// Squelette fait de groupes seuls : la trajectoire, et pour la caméra le champ puis cinq signaux.
static Octets squelette(const char* nom, bool camera) {
    const uint32_t canaux = camera ? 7 : 1, groupes = camera ? 3 : 1, trame = camera ? 48 : 32;
    Octets k(0xE0 + canaux * 0x28);
    mettreT(k, 0xC, nom);
    mettre32(k, 0x7C, canaux); mettre32(k, 0x80, canaux); mettre32(k, 0x88, groupes); mettre32(k, 0x90, trame); mettre32(k, 0x94, 16);
    mettre32(k, 0xC0, 12); mettre32(k, 0xC4, 4);
    const size_t g = k.size();
    k.resize(g + groupes * 0x30);
    mettreT(k, g + 4, "nal_entropytrajectoryposi"); mettre32(k, g + 0x28, 1);
    if (camera) {
        mettreT(k, g + 0x34, "nal_entropyfloat1"); mettre32(k, g + 0x54, 1); mettre32(k, g + 0x58, 1); mettre32(k, g + 0x5C, 32);
        mettreT(k, g + 0x64, "spidey_signal"); mettre32(k, g + 0x84, 2); mettre32(k, g + 0x88, 5);
    }
    aligner16(k);
    const size_t t = k.size();
    k.resize(t + trame);
    mettreF(k, t + 12, 1);
    for (float c : {0.01f, 0.001f, 0.001f}) mettreF(k, k.size(), c);
    return k;
}

// Trois images d'un réel : départ, puis avance constante (de -7 à 7).
static void reel(Octets& o, int depart, int avance) {
    Ecrivain f;
    f.mettre(1, 5); f.mettre(0, 1); f.mettre(uint32_t(depart + 32768), 16); f.mettre(uint32_t(avance + 8) << 1, 5); f.mettre(0, 1);
    o.push_back(uint8_t(f.o.size())); o.insert(o.end(), f.o.begin(), f.o.end());
}

static Octets mouvement(const char* role, int x, bool camera, bool coupe, uint32_t empreinte) {
    Octets a(0x90);
    mettre32(a, 0, 0x00B5B728); mettreT(a, 0xC, role); mettre32(a, 0x30, empreinte);
    mettreF(a, 0x38, 2 / 30.f); mettreF(a, 0x40, 30); mettre32(a, 0x44, 3); mettre32(a, 0x58, 16); mettre32(a, 0x64, 1); mettre32(a, 0x68, 50);
    mettre32(a, 0x80, 0xFFFFFFFF);
    mettreF(a, 0x90, 1); a.resize(0xC0);                       // échelle, puis la place de départ de la trajectoire
    if (camera) {
        mettreF(a, 0xC0, 1);
        mettre32(a, 0xC4, coupe ? 2 : 0);
        if (coupe) { mettreF(a, a.size(), 1 / 30.f); mettreF(a, a.size(), 2 / 30.f); }
        mettre32(a, a.size(), 1); mettreF(a, a.size(), 0.05f);  // une vibration douce
        for (int i = 0; i < 3; i++) mettre32(a, a.size(), 0);
    }
    mettre32(a, 0x54, uint32_t(a.size() - 0x90));
    mettre32(a, a.size(), 0);                                   // table des blocs : un seul
    reel(a, x, 5); reel(a, 200, 0); reel(a, 0, 0);
    Ecrivain r;
    for (int c = 0; c < 3; c++) { if (c < 2) r.mettre(0, 1); r.mettre(1, 5); r.mettre(0, 5); r.mettre(16, 5); r.mettre(0, 1); }
    a.push_back(uint8_t(r.o.size())); a.insert(a.end(), r.o.begin(), r.o.end());
    if (camera) {
        reel(a, 800, 1);
        while (a.size() % 4) a.push_back(0);
        for (int i = 0; i < 5; i++) { mettre32(a, a.size(), 4); mettre32(a, a.size(), 3); }
    }
    aligner16(a);
    return a;
}

static Octets plan(const char* nom, int x, uint32_t empreinte = 7) {
    Octets o(0x90);
    mettre32(o, 0, 0x00010101); mettre32(o, 0xC, 2); mettreT(o, 0x14, nom);
    mettre32(o, 0x30, 2); mettre32(o, 0x34, 0x90); mettreF(o, 0x3C, 5 / 30.f);
    mettreT(o, 0x54, "camera"); mettreT(o, 0x74, "pantin");
    for (int m = 0; m < 2; m++) {
        Octets c = mouvement("camera", x + m * 10, true, m == 0, 1), h = mouvement("heros", x + 100 + m * 10, false, false, empreinte);
        mettre32(c, 4, uint32_t(c.size()));
        const size_t t = o.size();
        mettre32(o, t, m ? 0 : uint32_t(0x10 + c.size() + h.size())); mettre32(o, t + 4, 2); mettre32(o, t + 8, 0x10); mettre32(o, t + 12, 0);
        o.insert(o.end(), c.begin(), c.end()); o.insert(o.end(), h.begin(), h.end());
    }
    return o;
}

static void ranger(Paquet& p, const char* nom, uint8_t type, const Octets& o) {
    p.ressources.push_back({nom, type, uint32_t(p.octets.size()), uint32_t(o.size())});
    p.octets.insert(p.octets.end(), o.begin(), o.end());
}
}  // namespace scenes_

static void scenes() {
    using namespace scenes_;
    Paquet p, jeu;
    ranger(jeu, "CAMERA", R_SQUELETTE, squelette("camera", true));
    ranger(p, "PANTIN", R_SQUELETTE, squelette("pantin", false));
    const Octets un = plan("essai_01", 1000);
    ranger(p, "ESSAI_01", R_SCENE, un);
    ranger(p, "ESSAI_02", R_SCENE, plan("essai_02", 5000));

    PlanScene q;
    verifier("scène : un plan lu", q.lire("essai_01", un) && q.nom == "ESSAI_01" && q.roles.size() == 2 && q.roles[1] == "HEROS" && q.morceaux.size() == 2 && q.squelettes.size() == 2);
    verifier("scène : morceaux bout à bout", q.morceaux.size() == 2 && std::fabs(q.morceaux[1].debut - 2 / 30.f) < 1e-5f && q.morceaux[1].bouts[1].taille > 0);
    Scene s;
    const bool lue = lire_scene({&p, &jeu}, {"cutscenes\\essai_01", "absent", "cutscenes\\essai_02"}, s);
    verifier("scène : plans enchaînés", lue && s.plans.size() == 2 && s.roles.size() == 1 && s.manques.empty() && std::fabs(s.duree - 10 / 30.f) < 1e-5f && std::fabs(s.debuts[1] - 5 / 30.f) < 1e-5f);
    if (!lue || s.roles.size() != 1) return;
    Scene::Instant i;
    auto x = [&](float t) { return s.a(t, i) ? i.vision.oeil.x : -1.f; };
    auto pres = [](float a, float b) { return std::fabs(a - b) < 2e-3f; };
    verifier("scène : caméra au départ", pres(x(0), 10) && pres(i.vision.oeil.y, 2) && pres(i.vision.avant.z, 1) && pres(i.vision.champ, 0.8f) && i.plan == 0 && !i.fini);
    verifier("scène : caméra entre deux images", pres(x(0.5f / 30), 10.025f));
    verifier("scène : pas de mélange pendant une coupe", pres(x(1.5f / 30), 10.05f) && i.poses.size() == 1 && i.poses[0].present && pres(i.poses[0].place.m[3][0], 11.05f));
    verifier("scène : morceau suivant", pres(x(3.5f / 30), 10.175f));
    verifier("scène : plan suivant", pres(x(5.5f / 30), 50.025f) && i.plan == 1);
    verifier("scène : fin tenue", pres(x(9), 50.2f) && i.fini);
    s.a(0, i);
    verifier("scène : morceau préparé d'avance", s.preparer(0) && !s.preparer(0));
    const auto v = s.vibrations(0, 0.1f);
    verifier("scène : vibration notée", v.size() == 1 && v[0].first == Scene::DOUCE && pres(v[0].second, 0.05f));
    verifier("scène : angles de la caméra", [&] {
        for (int k = 0; k < 200; k++) {
            const float c = float(k) * 0.37f - 3, e = float(k % 15) * 0.2f - 1.4f, r = float(k % 13) * 0.45f - 2.7f;
            const V3 av{std::sin(c) * std::cos(e), std::sin(e), std::cos(c) * std::cos(e)}, d{std::cos(c), 0, -std::sin(c)}, dr = d * std::cos(r) + vect(av, d) * std::sin(r);
            Scene::Vision w;
            w.avant = av; w.haut = vect(av, dr);
            float c2, e2, r2;
            w.angles(c2, e2, r2);
            if (std::fabs(std::remainder(c2 - c, 6.2831853f)) > 0.01f || std::fabs(e2 - e) > 0.01f || std::fabs(std::remainder(r2 - r, 6.2831853f)) > 0.01f) return false;
        }
        Scene::Vision w;
        w.avant = {0, -1, 0}; w.haut = {1, 0, 0};              // droit vers le sol
        float c2, e2, r2;
        w.angles(c2, e2, r2);
        return std::fabs(c2 - 1.5707963f) < 0.01f && std::fabs(r2) < 0.01f && std::fabs(w.champ_vertical(1) - w.champ) < 1e-5f;
    }());
    {   // un rôle dont le squelette manque ne gêne pas les autres
        Scene z;
        verifier("scène : squelette absent", !lire_scene({&p}, {"essai_01"}, z) && lire_scene({&jeu, &p}, {"essai_01"}, z) && z.roles.size() == 1);
        Paquet seul;
        ranger(seul, "ESSAI_01", R_SCENE, un);
        verifier("scène : caméra seule", lire_scene({&seul, &jeu}, {"essai_01"}, z) && z.roles.empty() && z.manques.size() == 1 && z.a(0, i) && pres(i.vision.oeil.x, 10));
    }
    // Données abîmées : refusées ou lues, jamais de débordement.
    for (size_t n = 0; n < un.size(); n += 5) { PlanScene z; z.lire("coupe", Vue(un.data(), n)); }
    std::mt19937 g(11);
    int refus = 0;
    for (int k = 0; k < 3000; k++) {
        Octets b = un;
        for (int j = 0; j < 3; j++) b[g() % (k % 2 ? b.size() : 0x160)] = uint8_t(g());
        Paquet z;
        ranger(z, "ESSAI_01", R_SCENE, b);
        z.ressources.push_back({"PANTIN", R_SQUELETTE, 0, 0});
        z.ressources.back().debut = uint32_t(z.octets.size());
        const Octets pantin = squelette("pantin", false);
        z.octets.insert(z.octets.end(), pantin.begin(), pantin.end());
        z.ressources.back().taille = uint32_t(pantin.size());
        Scene c;
        if (!lire_scene({&z, &jeu}, {"essai_01"}, c)) { refus++; continue; }
        for (float t = 0; t < 0.2f; t += 0.03f) { c.a(t, i); c.preparer(t); }
    }
    verifier("scène : données abîmées", refus > 100);
}

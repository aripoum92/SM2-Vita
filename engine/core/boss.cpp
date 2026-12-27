#include "boss.hpp"
#include "monde.hpp"
#include "reperes.hpp"
#include "scenes.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm2 {

namespace {
float norme(V3 v) { return std::sqrt(scal(v, v)); }
V3 a_plat(V3 v) { return {v.x, 0, v.z}; }
float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
}  // namespace

// ------------------------------------------------------------------ trajets

// Nombre de points en 0x34, points de 44 octets depuis 0x48, puis pour chacun un bloc selon son genre et ses arêtes ; les genres ferment
// la ressource, un mot par point. Les blocs commencent par la marque que le jeu met devant ses objets.
bool Chemin::lire(Vue v) {
    constexpr uint32_t MARQUE = 0x7ACE5BAD;
    noeuds.clear();
    nom = v.texte(0x10, 0x1C);
    const size_t n = v.u16(0x34), fin = n * 4;
    if (!n || n > 512 || !v.contient(0x48, n * 0x2C) || v.n < 0x48 + n * 0x2C + fin) return false;
    size_t o = 0x48 + n * 0x2C;
    for (size_t k = 0; k < n; k++) {
        const size_t q = 0x48 + k * 0x2C;
        Noeud x;
        x.p = {v.f32(q), v.f32(q + 4), v.f32(q + 8)};
        x.genre = int(v.u32(v.n - fin + k * 4));
        const size_t aretes = v.u8(q + 0x24), bloc = (o + 7) & ~size_t(7);
        const size_t mots = x.genre == GRIMPE || x.genre == SAUT ? 4 : x.genre == FIL ? 12 : x.genre == POSE ? 11 : 0;
        if (mots && v.u32(bloc + 4) == MARQUE) {
            const float d = v.f32(bloc + 8);
            if ((x.genre == SAUT || x.genre == FIL) && d > 0.05f && d < 30) x.duree = d;       // 1000 : au moteur de choisir
            o = bloc + mots * 4;
        }
        o = (o + aretes * 2 + 3) & ~size_t(3);
        if (!std::isfinite(x.p.x + x.p.y + x.p.z)) return false;
        noeuds.push_back(x);
    }
    return true;
}

bool Chemin::dans(V3 p) const {
    bool d = false;
    for (size_t i = 0, j = noeuds.size() - 1; i < noeuds.size(); j = i++) {
        const V3 a = noeuds[i].p, b = noeuds[j].p;
        if ((a.z > p.z) != (b.z > p.z) && p.x < (b.x - a.x) * (p.z - a.z) / (b.z - a.z) + a.x) d = !d;
    }
    return d;
}

V3 Chemin::milieu() const {
    V3 c;
    for (const Noeud& n : noeuds) c = c + n.p;
    return noeuds.empty() ? c : c * (1 / float(noeuds.size()));
}

void Cavale::partir(std::shared_ptr<const Chemin> c, V3 ou, float vitesse) {
    chemin = std::move(c);
    rang = 0; t = 0; reprise = 0; elan1 = {};
    allure = ARRET;
    if (chemin) etape(ou, vitesse);
}

void Cavale::etape(V3 ou, float vitesse) {
    if (!en_cours()) { allure = ARRET; return; }
    const std::vector<Chemin::Noeud>& l = chemin->noeuds;
    const Chemin::Noeud& n = l[rang];
    const bool vol = allure == SAUTE || allure == VOLE || allure == FIL;      // on arrive du ciel
    de = ou;
    vers = n.p;
    t = 0;
    const V3 e = vers - de;
    const float d = norme(e);
    if (n.genre == Chemin::SAUT || n.genre == Chemin::FIL) {
        allure = n.genre == Chemin::FIL ? FIL : vol ? VOLE : SAUTE;
        duree = n.duree > 0 ? n.duree : std::max(0.4f, d / 20);
    } else if (vol) {
        allure = n.genre == Chemin::GRIMPE ? GRIMPE : RETOMBE;
        duree = std::max(0.3f, d / std::max(16.f, norme(elan1)));
    } else if (std::fabs(e.y) > 3 && std::fabs(e.y) > 0.5f * norme(a_plat(e))) {
        allure = GRIMPE;                                                       // une paroi entre les deux
        duree = std::max(0.5f, d / 16);
    } else {
        allure = COURT;
        duree = std::max(0.05f, d / std::max(1.f, vitesse));
    }
    // Vitesses aux deux bouts : le vol passe par les points de passage sans cassure.
    const V3 corde = e * (1 / duree);
    elan0 = vol ? elan1 : corde * 1.0f + V3{0, 0, 0};
    const bool suite = (allure == SAUTE || allure == VOLE || allure == FIL) && rang + 1 < l.size() && l[rang + 1].genre != Chemin::COURSE;
    if (suite) {
        const V3 f = l[rang + 1].p - vers;
        const float reste = l[rang + 1].duree > 0 ? l[rang + 1].duree : std::max(0.3f, norme(f) / 20);
        elan1 = (e + f) * (1 / (duree + reste));
        if (!vol) elan0 = corde * 1.5f - elan1 * 0.5f;
    } else {
        elan1 = vol ? corde * 1.5f - elan0 * 0.5f : corde;
        if (allure == SAUTE) { elan0.y += 4; elan1.y -= 4; }
    }
    if (allure == FIL) ancre = (de + vers) * 0.5f + V3{0, 12 + 0.3f * d, 0};
}

void Cavale::avancer(V3& p, V3& avant, const Terrain* terrain, float vitesse, float dt) {
    if (reprise > 0) { reprise -= dt; if (reprise > 0) return; }
    if (!en_cours()) { allure = ARRET; return; }
    t += dt;
    const float k = duree > 0 ? borner(t / duree, 0, 1) : 1;
    V3 q;
    if (allure == COURT) q = de + (vers - de) * k;
    else {
        const float k2 = k * k, k3 = k2 * k;
        q = de * (2 * k3 - 3 * k2 + 1) + elan0 * (duree * (k3 - 2 * k2 + k)) + vers * (3 * k2 - 2 * k3) + elan1 * (duree * (k3 - k2));
    }
    Impact i;
    if (allure == COURT && terrain && terrain->sol(q + V3{0, 1.6f, 0}, 3.4f, i) && i.normale.y > 0.4f) q.y = i.point.y;
    const V3 d = a_plat(q - p);
    if (scal(d, d) > 1e-5f) avant = unite(a_plat(avant + (unite(d) - avant) * std::min(1.f, 10 * dt) + V3{avant.z, 0, -avant.x} * 0.01f));
    p = q;
    if (k < 1) return;
    if (allure == GRIMPE || allure == RETOMBE) reprise = allure == GRIMPE ? 0.45f : 0.12f;
    rang++;
    etape(p, vitesse);
}

// ------------------------------------------------------------------ fiches

// « NOM » genre 2, puis des fiches de 40 octets (geste, genre 1, nombre d'animations) ; ensuite, geste par geste, les animations : un
// en-tête de 16 octets avec la taille du lot, puis 64 octets par animation.
std::map<std::string, std::vector<std::string>> lire_gestes(Vue v) {
    std::map<std::string, std::vector<std::string>> r;
    for (const auto& g : table_des_gestes(v)) for (const auto& x : g.second) r[g.first].push_back(x.first);
    return r;
}

bool fin_de_plan(const std::string& nom, Vue v, const std::string& role, const Squelette& s, V3& ou, V3& avant) {
    PlanScene p;
    if (!p.lire(nom, v) || p.morceaux.empty() || s.trajectoire < 0) return false;
    const int r = p.role(role);
    const auto& bouts = p.morceaux.back().bouts;
    Animation x;
    if (r < 0 || size_t(r) >= bouts.size() || !bouts[size_t(r)].taille) return false;
    if (!x.lire_corps(Vue(p.octets).sous(bouts[size_t(r)].debut, bouts[size_t(r)].taille), 0, s) || x.images < 1) return false;
    const float* t = x.image(x.images - 1) + s.trajectoire;
    const M4 m = matrice({t[0], t[1], t[2], t[3]}, {t[4], t[5], t[6]});
    ou = {m.m[3][0], m.m[3][1], m.m[3][2]};
    const V3 a{m.m[2][0], 0, m.m[2][2]};
    if (scal(a, a) > 0.01f) avant = unite(a);
    return std::isfinite(ou.x + ou.y + ou.z);
}

using A = Attaque;
static const FicheBoss FICHES[] = {
    {"BLACK_CAT", "BLACK_CAT_MELEE", 1000, 0.4f, 1.6f, 9.5f, 1.4f, 1, "COMBAT_IDLE", "RUN", "", "", "",
        {{A::MELEE, "", "BCATTACKQ", "", 0, 2.1f, 0, 2.2f, 14, false, 0, 0.3f, 1}, {A::MELEE, "", "BCATTACKQQ", "", 0, 2.1f, 0, 2.2f, 14, false, 0, 0.3f, 1}, {A::MELEE, "", "BCATTACKQQQ", "", 0, 2.4f, 0, 2.6f, 26, true, 0, 0.8f, 1}}, {255, 255, 255, 255}, true},
    // Rhino court droit devant lui ; s'il manque sa cible et trouve un mur, il reste étourdi. Sa carapace arrête les deux tiers des coups.
    {"RHINO", "RHINO", 1000, 1.0f, 2.3f, 5.4f, 5, 0.35f, "RHIDL", "RHRUN", "RHDIZZY", "RHHITL", "RHDEATH",
        {{A::CHARGE, "RHWINDUP", "RHCHGRUN", "RHCHGRUN2DIZ", 6, 40, 13.75f, 1.9f, 22, true, 4, 1.2f, 1}, {A::MELEE, "RHIDL2SPINATCK", "RHSPINATCK", "RHSPINATCK2DIZ", 0, 4.5f, 3.5f, 3, 14, true, 2, 1, 3},
         {A::ONDE, "", "RHSTOMP", "", 0, 9, 14, 9, 10, true, 0.6f, 1.2f, 1}}},
    // Shocker tire deux rafales, frappe de près et prend du champ d'un bond.
    {"SHOCKER", "SHOCKER_MELEE", 700, 0.45f, 2.6f, 6.8f, 11, 0.5f, "SHKIDL", "SHKRUN", "SHKDONB", "SHKHITF1", "SHKFALL",
        {{A::TIR, "SHKWEAKBLASTCHRG", "SHKWEAKBLAST", "SHKWEAKBLAST2IDL", 4, 30, 24, 0.9f, 9, false, 0.8f, 1.2f, 2}, {A::PHARE, "SHKSTANDBLASTCHRG", "SHKSTANDBLASTLOOP", "SHKSTANDBLAST2IDL", 5, 40, 0.75f, 40, 8, false, 0.8f, 1.6f, 1},
         {A::CONE, "SHKSTANDBLASTCHRG", "SHKSTANDBLASTLOOP", "SHKSTANDBLAST2IDL", 0, 8, 0.9f, 9, 10, true, 0.8f, 1.4f, 1}, {A::ZERO, "SHKBLOCKCHG", "SHKSTANDBLASTLOOP", "SHKSTANDBLAST2IDL", 0, 18, 25, 15, 40, true, 1.6f, 1.6f, 1},
         {A::MELEE, "", "SHKPUN2", "", 0, 2.6f, 0, 2.1f, 9, false, 0.4f, 0.5f, 1}, {A::MELEE, "", "SHKPUNSHOCK", "", 0, 2.6f, 0, 2.4f, 14, true, 1.6f, 1, 1}, {A::MELEE, "", "SHKKCKJMPKCK", "", 1.5f, 4, 3, 2.2f, 14, true, 1, 1, 1}}, {255, 230, 120, 255}},
    {"SHOCKER_THUG", "SHOCKER_THUG", 60, 0.4f, 1.3f, 6, 9, 1, "TGSHIDL", "TGSHRUN", "TGSHWEBFACELOOP", "TGSHHITF1", "TGSHDEATH",
        {{A::TIR, "", "TGSHARMOUT", "", 5, 25, 20, 0.8f, 6, false, 0.6f, 2.2f, 1}, {A::MELEE, "", "TGSHLJAB", "", 0, 2.2f, 0, 1.9f, 7, false, 0.4f, 1, 1}, {A::MELEE, "", "TGSHBCKHAND", "", 0, 2.2f, 0, 2, 10, false, 0.6f, 1.2f, 1}}, {255, 230, 120, 255}},
    {"DOC_OCK_THUG", "DOC_OCK_THUG", 60, 0.4f, 1.5f, 6.1f, 9, 1, "TGDOCIDL", "TGDOCRUN", "TGDOCWEBFACELOOP", "TGDOCHITF1", "TGDOCDEATH",
        {{A::TIR, "", "TGDOCFIRE", "", 7, 25, 15, 1.4f, 9, true, 0.6f, 3, 1}, {A::MELEE, "", "TGDOCCOMBOA1", "", 0, 2.3f, 0, 2, 8, false, 0.5f, 1, 1}, {A::MELEE, "", "TGDOCKCK", "", 0, 2.3f, 0, 2, 9, false, 0.5f, 1, 1}}, {255, 140, 60, 255}},
    // Octopus : revers des bras mécaniques, puis il reste un instant à portée.
    {"DOCOCK", "DOC_OCK_MELEE", 1000, 0.8f, 2, 5, 3.5f, 0.5f, "DROCIDL", "DROCWALK", "DROCHIT", "DROCHIT", "DROCHITAIR",
        {{A::MELEE, "", "DROCSLAP", "", 0, 4.5f, 1, 3.8f, 12, true, 1.6f, 1.2f, 1}, {A::TIR, "", "DROCAIRSLAP", "", 7, 30, 17, 1.2f, 14, true, 1, 2, 1}, {A::ONDE, "", "DROCAIR2IDL", "", 0, 8, 13, 8, 10, true, 1.2f, 1.6f, 1}}, {170, 170, 180, 255}},
    {"CRAZYCLOWN", "MRHOPNHACK_MELEE", 100, 0.5f, 2.5f, 4, 4, 1, "CCIDL", "CCIDL", "CCSTUN", "CCHIT2STUN", "CCDEATH",
        {{A::BOND, "CCLNCH2", "CCFLY", "CCLND2IDL", 2.5f, 14, 9, 1.9f, 10, true, 1, 0.8f, 1}, {A::MELEE, "", "CCCHOPYOU", "", 0, 2.4f, 0, 2.1f, 10, false, 0.8f, 0.8f, 1}}},
    {"MYSTLILROBOT", "MYSTLILROBOT", 45, 0.5f, 3, 6, 8, 1, "MLBIDL", "MLBIDL", "MLBHITB", "MLBHITF", "MLBBIGHIT1",
        {{A::TIR, "", "MLBFIRE", "", 3, 28, 22, 0.8f, 6, false, 0.5f, 2, 1}, {A::MELEE, "", "MLBATTACKL", "", 0, 2.4f, 0, 2, 6, false, 0.5f, 1.2f, 1}}, {120, 255, 120, 255}, false, 0.35f},
    {"EVIL_SPIDEY", "COMMANDO_MELEE", 100, 0.4f, 2, 6.1f, 3, 1, "SMIDL", "SMRUN18", "SM2WEBTIED", "SMIDLHITHIGH", "SMJMPTWOFLY",
        {{A::BOND, "SMJMPTWOLNCH", "SMJMPTWOFLY", "SMJMPTWOLND", 4, 16, 11, 1.8f, 9, true, 0.5f, 1, 1}, {A::MELEE, "", "SMAIRATTACK1", "", 0, 2.6f, 2, 2.1f, 8, false, 0.6f, 0.8f, 1}}, {230, 230, 235, 255}},
    {"ARMORED_THUG", "ARMORED_THUG", 300, 0.9f, 0.6f, 1.2f, 8, 0.5f, "TGARMIDLOFFL", "TGARMWALK_L", "TGARMHITHIGHUPPERF", "TGARMHITHIGHUPPERF", "TGARMDEATH",
        {{A::TIR, "", "TGARMIDLOFFL", "", 4, 35, 18, 1.4f, 12, true, 1.2f, 2.2f, 1}, {A::ONDE, "", "TGARMHITBIGBL", "", 0, 6, 12, 6, 10, true, 0.8f, 1.5f, 1}}, {255, 160, 60, 255}},
    // Le lézard fonce, mord et crache de loin.
    {"MINION_LIZARD", "MINION_LIZARD", 60, 0.45f, 1.8f, 6.5f, 3, 1, "LZMNIDL1", "LZMNRUN", "LZMNHITF2", "LZMNHITF1", "LZMNDEATH",
        {{A::MELEE, "", "LZMNCLAWCOMBO", "", 0, 2.4f, 0, 2.1f, 9, false, 0.5f, 0.9f, 2}, {A::MELEE, "", "LZMNBITEL", "", 0, 2.2f, 0, 2, 7, false, 0.4f, 0.8f, 1}, {A::MELEE, "", "LZMNHEADRAM", "", 1.5f, 3.5f, 2, 2.2f, 10, true, 0.7f, 1.2f, 1},
         {A::TIR, "", "LZMNSPIT", "", 7, 22, 14, 0.8f, 6, false, 0.6f, 2.6f, 1}}, {150, 230, 90, 255}},
    // Calypso garde ses distances, lance feu et glace, et repousse qui s'approche ; après un sort elle souffle un instant.
    {"CALYPSO", "CALYPSO_MELEE", 700, 0.45f, 1.6f, 6, 10, 0.6f, "CAIDL", "CARUN", "CATIRED", "CAFACING", "CATIRED",
        {{A::TIR, "CAENGYCHG", "CAENGYFIRE", "", 5, 35, 20, 1, 10, false, 0.8f, 1.6f, 2}, {A::TIR, "CASUMENGY", "CABLAST", "", 6, 35, 24, 1.4f, 16, true, 2, 2, 1},
         {A::MELEE, "", "CAJCKYF", "", 0, 2.6f, 0, 2.3f, 9, false, 0.5f, 0.7f, 1}, {A::ONDE, "", "CAAIRPUSH", "", 0, 7, 13, 7, 10, true, 1.4f, 1.8f, 1}}, {255, 140, 50, 255}},
    {"WOODENDUMMY", "", 40, 0.4f, 2, 4, 0, 1, "WDIDL", "WDFWDSLIDE", "WDHIT", "WDHIT", "WDHIT", {}},        // le mannequin de la salle d'arcade
    {"MYSTERIO", "", 60, 0.4f, 1.1f, 3, 0, 1, "MYIDL", "MYRUN", "MYIDL", "MYIDL", "MYKNOCKDOWN", {}},
};
static uint32_t mot(float v) { uint32_t b; std::memcpy(&b, &v, 4); return b; }

// Un chef dont le paquet a un script d'objet : ce script crée ses effets (mains qui luisent, faisceau, sphères, écran blanc) et sait les
// montrer. Nous ne faisons que l'appeler au bon moment, comme le jeu.
bool Monde::armer(Entite& e) {
    const Paquet* p = coulisses.paquet_qui_a(e.modele, R_SCRIPT);
    if (!p) return false;
    for (const Ressource& x : p->ressources) if (x.type == R_MODELE && !x.nom.compare(0, 3, "FX_") && !gabarits_.count(x.nom)) gabarit(*p, x.nom);
    if (!attaches_.count(e.modele)) {
        const Ressource* r = p->trouver(e.modele, R_SCRIPT);
        if (!r || !machine.charger(e.modele, p->vue(*r))) return false;
        attaches_.insert(e.modele);
    }
    e.instance = machine.instancier(e.modele, "ENX_MASTER_OBJECT", {e.numero});
    return e.instance != 0;
}

// Les effets que chacun a dans son paquet, d'après leurs noms : au départ du tir, pendant, à l'arrivée ; et son onde.
// Une bouche qui se charge : l'éclair de Shocker part 1,75 s après le début de son effet.
struct Etincelles { const char *modele, *bouche, *vol, *impact, *onde, *charge = ""; };
static const Etincelles& etincelles(const FicheBoss& f, bool glace) {
    static const Etincelles L[] = {
        {"SHOCKER", "", "PS_SHCKER_WPN_SNGBLST", "PS_SHCKER_LHMAIN_HIT", "", "PS_SHCKER_WPNLTMF"},
        {"SHOCKER_THUG", "PS_SHCKER_MULTIBLAST_MFTG", "PS_SHCKER_WPN_SNGBLSTH", "PS_SHCKRWPN_01EXPTG", ""},
        {"CALYPSO", "PS_CLPFIREBALLCAST", "PS_CLPFIREBALL", "PS_CLPFIREBALLEXP", "PS_CLPAIRPUSH"},
        {"CALYPSO", "PS_CLPICEBALLCAST", "PS_CLPICEBALL", "PS_CLPICEBALLEXP", "PS_CLPAIRPUSH"},
        {"MYSTLILROBOT", "PS_FLYLASERMUZ", "", "", ""},
        {"DOC_OCK_THUG", "", "PS_GENGRENAMAIN", "PS_GENAEXP", ""},
        {"ARMORED_THUG", "PS_ATACMUZ", "", "PS_GENAEXP", ""},
        {"", "", "", "", ""}};
    size_t k = 0;
    while (*L[k].modele && std::strcmp(L[k].modele, f.modele)) k++;
    return L[k + (glace && !std::strcmp(L[k].modele, "CALYPSO") ? 1 : 0)];
}

const FicheBoss* fiche_boss(const std::string& m) { for (const FicheBoss& f : FICHES) if (m == f.modele) return &f; return nullptr; }

const char* squelette_de_voleur(const std::string& m) {
    for (const char* n : {"JEWEL_THIEFA", "JEWEL_THIEFB", "ART_THIEFA", "ART_THIEFB", "PRISONER_RUFUS", "AUCTIONEER", "ARMS_DEALER"}) if (m == n) return "thug_1";
    return m == "PRISONER_SLICK" ? "thug_3" : nullptr;
}

std::shared_ptr<const ModeleActeur> charger_boss(Archive& a, const Paquet& p, const std::string& nom) {
    auto m = std::make_shared<ModeleActeur>();
    if (const Ressource* r = p.trouver(nom, R_ENTITE)) { m->armes = lire_armes(p.vue(*r)); m->voix = lire_voix(p.vue(*r)); m->combat = lire_combat(p.vue(*r)); }
    if (const char* s = squelette_de_voleur(nom)) return m->p.charger(a, p.nom, nom, s) ? m : nullptr;       // ses animations : celles du combat
    if (const Ressource* r = p.trouver(nom, R_ENTITE)) m->table = lire_gestes(p.vue(*r));
    if (!m->p.charger(a, p.nom, nom)) {                    // pas de peau : un corps rigide, une pièce par os
        std::string s = nom;
        for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32);
        auto os = std::make_shared<Squelette>();
        bool lu = false;
        for (const Ressource& r : p.ressources) if (!lu && r.type == R_SQUELETTE && p.vue(r).texte(0xC, 32) == s) lu = os->lire(p.vue(r));
        auto q = std::make_shared<Marionnette>();
        if (!lu || !q->charger({&p}, nom, os, Lumiere())) return nullptr;
        m->p.squelette = *os;
        m->pantin = q;
    }
    m->p.prendre_animations(a, p.nom);
    if (nom == "DOCOCK") m->second = charger_boss(a, p, "OCRIG");
    const FicheBoss* f = fiche_boss(nom);
    if (!f) return m;
    m->marche = f->marche; m->course = f->course;
    for (auto [g, n] : {std::pair<const char*, const char*>{"IDLE", f->debout}, {"RUN", f->pas}, {"WALK", f->pas}}) if (*n && !m->table.count(g)) m->table[g] = {n};
    for (const auto& x : m->p.toutes()) {
        const Ressource* r = p.trouver(x.first, R_ANIMATION);
        Reperes k;
        if (!r || !lire_reperes(p.vue(*r), m->p.squelette, k)) continue;
        const float t = k.premier(0) >= 0 ? k.premier(0) : k.premier(3);             // canal 0 : un coup ; canal 3 : un tir, le sol frappé
        if (t >= 0) m->porte[x.first] = t;
    }
    return m;
}

bool Chemin::boucle() const { return noeuds.size() > 2 && norme(noeuds.front().p - noeuds.back().p) < 40; }

float Chemin::longueur() const {
    float l = 0;
    for (size_t k = 0; k + 1 < noeuds.size() + (boucle() ? 1 : 0); k++) l += norme(noeuds[(k + 1) % noeuds.size()].p - noeuds[k].p);
    return l;
}

V3 Chemin::a(float s, V3* vers) const {
    if (noeuds.empty()) return {};
    if (boucle()) { const float l = std::max(1.f, longueur()); s = std::fmod(std::fmod(s, l) + l, l); }
    const size_t n = noeuds.size(), fin = n + (boucle() ? 1 : 0);
    for (size_t k = 0; k + 1 < fin; k++) {
        const V3 u = noeuds[k].p, d = noeuds[(k + 1) % n].p - u;
        const float l = norme(d);
        if (s > l && k + 2 < fin) { s -= l; continue; }
        if (vers && l > 0.01f) *vers = d * (1 / l);
        return u + d * (l > 0.01f ? borner(s / l, 0, 1) : 0.f);
    }
    return noeuds.back().p;
}

float Chemin::pres(V3 p) const {
    const size_t n = noeuds.size(), fin = n + (boucle() ? 1 : 0);
    float l = 0, ou = 0, mieux = 1e30f;
    for (size_t k = 0; k + 1 < fin; k++) {
        const V3 u = noeuds[k].p, d = noeuds[(k + 1) % n].p - u;
        const float c = norme(d), t = c > 0.01f ? borner(scal(p - u, d) / (c * c), 0, 1) : 0, e = norme(u + d * t - p);
        if (e < mieux) { mieux = e; ou = l + t * c; }
        l += c;
    }
    return ou;
}

// ------------------------------------------------------------------ dans le monde

std::shared_ptr<const Chemin> Monde::chemin(const std::string& nom) {
    auto c = std::make_shared<Chemin>();
    const std::string n = majuscules(nom);
    if (!coulisses.chercher(n, R_CHEMIN, [&](Vue v) { return c->lire(v); })) return nullptr;
    return c;
}

bool Monde::engager(Entite& e) {
    if (squelette_de_voleur(e.modele)) {
        auto m = coulisses.modele(e.modele);
        if (!m && !coulisses.oisif()) return false;      // son paquet arrive
        if (m) combat->tenue(e.modele, std::shared_ptr<const Personnage>(m, &m->p));
    }
    return combat->engager(e.numero, e.modele, e.p, *terrain);
}

// Un trajet pour une entité ; vide : elle s'arrête. Les voyous et les machines le suivent aussi.
void Monde::suivre(uint32_t n, const std::string& nom) {
    Entite* e = entite(n);
    if (!e) return;
    if (!e->acteur && !e->voyou && !e->boss) { e->rail = nullptr; e->rail_voulu = nom; return; }       // une machine
    if (!e->boss) e->boss = std::make_shared<Boss>();
    Boss& b = *e->boss;
    b.attend.clear();
    // Dans le hangar du dernier combat et dans l'arène, ce trajet borne son terrain : il s'y bat, il ne s'enfuit pas.
    if (nom.empty() || majuscules(nom) == "OCK_FINAL_BATTLE" || majuscules(nom) == "OCK_FIGHT_ARENA") { b.cavale.partir(nullptr, {}, 1); return; }
    b.attend = nom;
}

// Une machine avance le long de son trajet. Son allure vient de ses variables, que les scripts changent en route.
void Monde::rouler(Entite& e, float dt) {
    if (!e.rail_voulu.empty()) {
        e.rail = chemin(e.rail_voulu);
        if (!e.rail || e.rail->noeuds.size() < 2) { e.rail = nullptr; return; }       // son paquet arrive
        e.rail_voulu.clear();
        e.rail_s = e.rail->pres(e.p);
    }
    if (!e.rail) return;
    const bool train = !e.modele.compare(0, 9, "ITM_TRAIN");
    if (Entite* t = e.locomotive ? entite(e.locomotive) : nullptr) e.rail_s = t->rail_s - VOITURE_METRO;
    else {
        auto r = e.priorites.find("PATROL");
        if (e.suspendu || (r != e.priorites.end() && r->second <= 0)) return;
        e.rail_s += (e.rail_vitesse >= 0 ? e.rail_vitesse : train ? 24.f : 9.f) * dt;
        const float l = e.rail->longueur();
        if (e.rail->boucle()) { if (e.rail_s > l) e.rail_s -= l; } else e.rail_s = std::min(e.rail_s, l);
    }
    V3 vers{0, 0, 1};
    const V3 but = e.rail->a(e.rail_s, &vers);
    const float d = norme(but - e.p);
    e.p = d > 2 && !e.rail->boucle() ? e.p + (but - e.p) * std::min(1.f, 25 * dt / d) : but;      // l'hélicoptère rejoint son trajet sans sauter
    const V3 z = {vers.x, train ? vers.y : 0, vers.z};
    e.avant = unite(e.avant * std::max(0.f, 1 - 3 * dt) + unite(z) * std::min(1.f, 3 * dt + (train ? 1.f : 0.f)));
    e.haut = {0, 1, 0};
    e.change = true;
}

void Monde::wagons(V3 pres, std::vector<Bloc>& l) const {
    for (const Fiche_& i : rares_) {
        if (!i.e) continue;
        const Entite& e = *i.e;
        if (!e.rail || !e.visible || !e.gabarit || e.gabarit->boite.vide() || e.modele.compare(0, 9, "ITM_TRAIN") || norme(e.p - pres) > 150) continue;
        const Entite* t = &e;                              // l'allure est celle de la voiture de tête
        for (int k = 0; k < 4 && t->locomotive; k++) { const auto q = entites_.find(t->locomotive); if (q == entites_.end()) break; t = &q->second; }
        const Boite& b = e.gabarit->boite;
        const V3 z = unite({e.avant.x, 0, e.avant.z}), x{z.z, 0, -z.x}, m = (b.min + b.max) * 0.5f;
        Bloc w;
        w.avant = z;
        w.centre = e.p + x * m.x + z * m.z + V3{0, b.min.y, 0};
        w.demi_largeur = (b.max.x - b.min.x) / 2; w.demi_longueur = (b.max.z - b.min.z) / 2; w.hauteur = b.max.y - b.min.y;
        w.vitesse = t->suspendu ? V3() : e.avant * (t->rail_vitesse >= 0 ? t->rail_vitesse : 24.f);
        l.push_back(w);
    }
}

void Monde::metro() {
    if (!voie_ || (metro_ && entite(metro_))) return;
    uint32_t avant = 0;
    for (const char* n : {"TRAIN01", "TRAIN02", "TRAIN03"}) {
        const uint32_t v = creer("vehicles\\entities\\itm_trainb", n, "CITY");
        Entite* e = entite(v);
        if (!e) return;
        e->portee = 1000;
        e->locomotive = avant;
        e->rail = voie_;
        e->p = {-823, 35.1f, 400};
        e->rail_s = voie_->pres(e->p);
        if (!avant) metro_ = v;
        avant = v;
    }
}

void Monde::bondir(uint32_t n, V3 but) {
    Entite* e = entite(n);
    if (!e || !e->boss) return;
    const V3 de = position(n) - V3{0, 1, 0};
    auto c = std::make_shared<Chemin>();
    const float d = norme(but - de);
    if (d < 0.8f) return;
    c->noeuds = {{(de + but) * 0.5f + V3{0, 1.5f + 0.2f * d, 0}, Chemin::SAUT, 0.3f + d * 0.03f}, {but, Chemin::POSE, 0}};
    e->boss->attend.clear();
    e->boss->cavale.partir(c, de, 8);
    e->variables["AI_REACHED_DEST"] = 0;
}

bool Monde::en_cavale(uint32_t n) { const Entite* e = entite(n); return e && e->boss && (e->boss->cavale.en_cours() || !e->boss->attend.empty()); }

void Monde::mener(Entite& e, float dt, Signaux& signaux) {
    Boss& b = *e.boss;
    const float vitesse = b.fiche ? b.fiche->course : 6;
    if (!b.scene.empty() && (b.place || (e.acteur && e.acteur->modele))) {      // comme à sa dernière image de la scène
        V3 ou, avant;
        for (size_t k = b.scene.size(); !b.place && k--;) {
            const std::string nom = majuscules(b.scene[k].substr(b.scene[k].find_last_of('\\') + 1));
            if (!coulisses.chercher(nom, R_SCENE, [&](Vue v) { return fin_de_plan(nom, v, e.nom, e.acteur->modele->p.squelette, ou, avant); })) continue;
            e.acteur->pieds = ou; e.acteur->avant = avant; e.acteur->pose = false; e.p = ou + V3{0, 1, 0};
            break;
        }
        b.scene.clear();
    }
    if (!b.attend.empty()) if (auto c = chemin(b.attend)) {
        V3 ou = position(e.numero) - V3{0, 1, 0};
        b.cavale.partir(c, ou, vitesse);
        b.attend.clear();
    }
    if (e.suspendu) dt = 0;
    dt *= b.rythme;
    b.filin = false;
    if (!e.acteur) return;
    Acteur& a = *e.acteur;
    Cavale& c = b.cavale;
    const bool court = c.en_cours();
    if (!court && !e.variables.empty()) { auto r = e.variables.find("AI_REACHED_DEST"); if (r != e.variables.end() && !a.va) r->second = 1; }
    if (!court) { combattre(e, dt, signaux); return; }
    if (b.combat && combat) combat->mener(e.numero).gele = true;
    c.avancer(a.pieds, a.avant, terrain, vitesse, dt);
    a.pose = true;
    a.va = false;
    if (!a.modele) return;
    auto jouer = [&](const char* geste, bool boucle, float fondu, float allure = 1) { std::string s = a.modele->geste(geste); if (s.empty() && !std::strncmp(geste, "SPRINT_", 7)) s = a.modele->geste(geste + 7); if (s.empty()) s = a.modele->geste(std::strstr(geste, "FLY") ? "JUMP_FLY" : "RUN"); if (!s.empty()) a.anim.jouer(s.c_str(), boucle, fondu, allure); };
    switch (c.allure) {
    case Cavale::ARRET: jouer("COMBAT_IDLE", true, 0.2f); break;
    case Cavale::COURT: jouer(c.reprise > 0 ? "FAST_SPRINT_JUMP_LAND" : "SPRINT", c.reprise <= 0, 0.12f); break;
    case Cavale::SAUTE: if (c.t < 0.3f) jouer("SPRINT_JUMP_LAUNCH", false, 0.08f); else jouer("SPRINT_JUMP_FLY_FLYING", true, 0.15f); break;
    case Cavale::VOLE: jouer("SPRINT_JUMP_FLY_FLYING", true, 0.15f); break;
    case Cavale::FIL: {                    // pendue au filin : huit poses selon le sens du mouvement
        static const char* const POSES[8] = {"SWING_V_0", "SWING_V_45", "SWING_V_90", "SWING_V_135", "SWING_V_180", "SWING_V_225", "SWING_V_270", "SWING_V_315"};
        const V3 m = unite(a.pieds - c.ancre);
        const float angle = std::atan2(scal(m, a.avant), -m.y);                 // 0 : à l'aplomb
        jouer(POSES[int(std::lround(angle / 0.7854f) + 8) % 8], true, 0.25f);
        b.filin = true; b.bouts[0] = c.ancre; b.bouts[1] = a.os("BIP01 R HAND");
        break;
    }
    case Cavale::RETOMBE: jouer(c.duree - c.t < 0.18f ? "SPRINT_JUMP_LAND" : "SPRINT_JUMP_FLY_FLYING", c.duree - c.t >= 0.18f, 0.12f); break;
    case Cavale::GRIMPE: jouer(c.duree - c.t < 0.25f ? "CLIMB_UP_ZIP_LAND" : "ZIP_FLY", c.duree - c.t >= 0.25f, 0.12f); break;
    }
    a.anim.avancer(dt);
}

// ------------------------------------------------------------------ le combat

namespace {
constexpr float FORCE = Combat::VIE_HEROS / 100;          // nos dégâts sont écrits en centièmes de la vie du héros ; ceux du disque, en points

// En l'air : les murs l'arrêtent, le vide non.
bool glisser(V3& p, V3 v, float rayon, const Terrain& t, float dt) {
    V3 q = p + v * dt, n;
    const bool touche = t.collision.repousser(q, rayon, n);
    Impact i;
    const V3 e = q - p;
    const float l = norme(e);
    if (l > 0.001f && t.collision.rayon(p, e, l + rayon * 0.5f, i)) return false;
    p = q;
    return !touche;
}

// Un pas au sol : ni dans un mur, ni au-dessus du vide. Faux quand quelque chose l'arrête.
bool pas(V3& pieds, V3 v, float rayon, const Terrain& t, float dt) {
    V3 p = pieds + v * dt;
    bool libre = true;
    for (const Collision* c : {&t.mobilier, &t.collision}) {
        V3 b = p + V3{0, 0.9f + rayon * 0.3f, 0}, n;
        if (c->repousser(b, rayon, n)) { p.x = b.x; p.z = b.z; if (scal(n, unite(v)) < -0.5f) libre = false; }
    }
    Impact i;
    const V3 e = a_plat(p - pieds);
    const float l = norme(e);
    if (l > 0.001f && t.collision.rayon(pieds + V3{0, 0.9f, 0}, e, l + 0.1f, i) && std::fabs(i.normale.y) < 0.5f) return false;
    if (!t.sol(p + V3{0, 1, 0}, 2.2f, i) || i.normale.y < 0.6f) return false;
    p.y = i.point.y > pieds.y ? i.point.y : std::max(i.point.y, pieds.y - 8 * dt);
    pieds = p;
    return libre;
}

void pivoter(V3& avant, V3 vers, float vite) {
    V3 n = avant + (vers - avant) * std::min(1.f, vite);
    if (scal(avant, vers) < -0.95f) n = n + V3{avant.z, 0, -avant.x} * 0.3f;
    avant = unite(a_plat(n));
}
}  // namespace

void Monde::combattre(Entite& e, float dt, Signaux& signaux) {
    Boss& b = *e.boss;
    Acteur& a = *e.acteur;
    const FicheBoss* f = b.fiche;
    if (!f || !a.modele) { a.avancer(terrain, {}, dt); return; }
    if (!e.variables.count("MAX_HIT_POINTS")) e.variables["MAX_HIT_POINTS"] = a.modele->combat.vie > 0 && a.modele->combat.vie < 5000 ? float(a.modele->combat.vie) : f->vie;
    const float max = std::max(1.f, e.variables["MAX_HIT_POINTS"]);
    if (!e.variables.count("HIT_POINTS")) e.variables["HIT_POINTS"] = max;
    float& vie = e.variables["HIT_POINTS"];
    vie = std::min(vie, max);                             // un script le soigne en lui donnant plus qu'il ne peut avoir : Rhino, 1000 pour 450
    auto passer = [&](Boss::Etat x, float duree) { b.etat = x; b.depuis = 0; b.duree = duree; b.porte = false; };
    auto geste = [&](const char* n, bool boucle, float fondu, float allure = 1) { if (n && *n) { const std::string g = a.modele->geste(n); if (!g.empty()) a.anim.jouer(g.c_str(), boucle, fondu, allure); } };
    auto duree_de = [&](const char* n, float sinon) { const Animation* x = n && *n ? a.modele->p.animation(a.modele->geste(n)) : nullptr; return x ? x->duree : *n ? sinon : 0.f; };
    if (e.mort && vie > 0) { e.mort = false; passer(Boss::ATTEND, 0); }      // le script l'a remis sur pied
    if (b.combat) for (bool glace : {false, true}) {       // prêts avant son premier tir
        const Etincelles& z = etincelles(*f, glace);
        for (const char* n : {z.bouche, z.vol, z.impact, z.onde, z.charge}) if (*n) effet(n, e.script);
    }
    auto p = e.priorites.find(f->service);
    const bool pendu = e.variables[std::string(f->service) + ".START_HANGING"] > 0;
    const bool actif = combat && terrain && !f->attaques.empty() && !pendu && !e.suspendu && e.visible && dt > 0 && (p == e.priorites.end() ? !f->allie : p->second > 0);
    Adversaire* moi = combat && (actif || b.combat) && !(e.mort && !combat->trouver(e.numero)) ? &combat->mener(e.numero) : nullptr;
    const bool tourelle = e.variables[std::string(f->service) + ".TURRET_MODE"] > 0;                 // sur son socle, à l'abri : il ne fait que tirer
    if (moi) {
        b.combat = true;
        moi->gele = !actif && !e.mort;
        moi->visible = e.visible && a.pose;
        moi->pieds = moi->sur = a.pieds; moi->avant = a.avant; moi->sante = borner(vie / max * 100, 0, 100);
        moi->etat = e.mort ? Adversaire::HORS_COMBAT : b.etat == Boss::ANNONCE ? Adversaire::FRAPPE : Adversaire::GUETTE;
        moi->porte = false;
        if (f->allie) moi->gele = true;                   // le joueur ne la frappe pas
        // Ce que le joueur vient de lui faire.
        const bool a_l_abri = b.sert == Attaque::ZERO && b.etat == Boss::ANNONCE;              // il se charge derrière son bouclier : le coup rebondit
        if (moi->recu > 0 && a_l_abri) {
            machine.appeler(e.instance, "shocker_invincible_block(");
            combat->chocs.push_back({4, moi->recu_sens * -1.f, true});
            moi->recu = 0;
        }
        if (moi->recu > 0 && !e.mort && actif && !f->allie) {
            const float d = moi->recu * (tourelle ? 0.15f : 1);
            vie = std::max(0.f, vie - d);
            b.cumul += d;
            signaux.push_back({e.numero, "entity::DAMAGED"});
            b.chute = moi->recu_sens;
            if (vie > 0 && (b.etat == Boss::APPROCHE || b.etat == Boss::RECUPERE || (f->armure >= 1 && b.etat != Boss::TOUCHE))) passer(Boss::TOUCHE, std::min(0.7f, duree_de(f->touche, 0.5f)));
            else if (vie > 0 && b.etat == Boss::ETOURDI && b.cumul > max * 0.16f) { passer(Boss::APPROCHE, 0); b.attente = 0.6f; }      // il se reprend
        }
        if (moi->recu_toile && !e.mort && actif && !f->allie && f->armure >= 1) { signaux.push_back({e.numero, "entity::BEING_WEBBED"}); b.cumul = 0; passer(Boss::ETOURDI, 2.4f); }
        moi->recu = 0; moi->recu_fort = moi->recu_toile = false;
    }
    if (vie <= 0 && !e.mort) {
        e.mort = true;
        passer(Boss::MORT, 0);
        signaux.push_back({e.numero, "entity::DESTROYED"});
        geste(f->mort, false, 0.1f);
        if (moi) { moi->etat = Adversaire::HORS_COMBAT; moi->sante = 0; }
    }
    b.depuis += dt;
    b.recharge -= dt;
    if (b.sert && ((b.etat != Boss::ANNONCE && b.etat != Boss::ATTAQUE) || !actif)) {      // interrompu ou fini : son script éteint tout
        machine.appeler(e.instance, b.sert == Attaque::PHARE ? "shocker_lighthouse_going_out_of_service(" : b.sert == Attaque::CONE ? "shocker_cone_going_out_of_service(" : "shocker_groundzero_going_out_of_service(");
        b.sert = 0;
    }
    if (b.combat && !e.instance && e.modele == "SHOCKER") armer(e);
    if (b.etat == Boss::MORT) {
        if (b.depuis < 0.5f && terrain && f->vol <= 0) pas(a.pieds, b.chute * 3, f->rayon, *terrain, dt);
        Impact i;
        if (f->vol > 0 && terrain && !terrain->sol(a.pieds + V3{0, 0.4f, 0}, 0.75f, i)) glisser(a.pieds, a_plat(b.chute) * 2 + V3{0, -9.8f * std::min(2.f, b.depuis), 0}, 0.2f, *terrain, dt);      // il tombe
        if (b.depuis > 7 && max <= 100) e.visible = false;
        a.anim.avancer(dt);
        return;
    }
    if (!actif) {
        if (pendu) { geste("HANG_IDLE", true, 0.2f); a.anim.avancer(dt); return; }
        if (b.etat != Boss::ATTEND) passer(Boss::ATTEND, 0);
        a.avancer(terrain, a.suit ? position(a.suit) - V3{0, 1, 0} : V3(), dt);
        return;
    }
    if (a.va && b.etat <= Boss::APPROCHE) { a.avancer(terrain, {}, dt); return; }                 // le script l'envoie quelque part
    if (f->vol > 0) a.pose = true;
    if (!a.pose) { a.avancer(terrain, {}, dt); return; }

    // Contre qui : le joueur, ou pour une alliée l'ennemi le plus proche.
    V3 lui = pieds_;
    Adversaire* autre = nullptr;
    if (f->allie) {
        float mieux = 40;
        for (Adversaire& x : combat->groupe) if (x.id != e.numero && !x.gele && x.debout() && norme(x.pieds - a.pieds) < mieux) { mieux = norme(x.pieds - a.pieds); autre = &x; }
        if (!autre) { geste(f->debout, true, 0.25f); a.anim.avancer(dt); return; }
        lui = autre->pieds;
    }
    const V3 ecart = lui - a.pieds;
    const float d = norme(a_plat(ecart)), dy = std::fabs(ecart.y - f->vol);
    const V3 u = d > 0.05f ? a_plat(ecart) * (1 / d) : a.avant;
    auto hasard = [&](float x, float y) { b.graine = b.graine * 1664525u + 1013904223u + e.numero; return x + (y - x) * float(b.graine >> 8 & 0xFFFF) / 65535; };
    auto degats_de = [&](const Attaque& q) {               // en points de vie : ceux du geste s'il en a, sinon les nôtres
        const auto x = a.modele->combat.coups.find(q.geste);
        return x == a.modele->combat.coups.end() ? q.degats * FORCE : float(x->second.degats);
    };
    auto toucher = [&](const Attaque& q, V3 sens) {
        if (autre) combat->blesser(*autre, q.degats, sens, q.projette);
        else combat->chocs.push_back({degats_de(q), sens, q.projette});
    };
    const Attaque& q = f->attaques[size_t(b.choix) % f->attaques.size()];
    // Ce que le script règle : le piquet et sa longueur, le temps entre deux attaques.
    const std::string service = std::string(f->service) + ".";
    const auto rayon = e.variables.find(service + "TETHER_RADIUS");
    const auto piquet = e.champs.find(service + "TETHER_POINT");
    const float laisse = rayon != e.variables.end() && piquet != e.champs.end() ? std::max(3.f, rayon->second) : 0;
    auto tenu = [&](V3 v) { return laisse > 0 && norme(a_plat(a.pieds - piquet->second)) > laisse && scal(a_plat(v), a_plat(piquet->second - a.pieds)) < 0; };
    const auto delai = e.variables.find(service + "BETWEEN_ATTACK_TIME");
    const float repos = delai != e.variables.end() ? borner(delai->second, 0.4f, 6) : q.repos * hasard(0.7f, 1.3f);
    switch (b.etat) {
    case Boss::ATTEND:
        geste(f->debout, true, 0.25f);
        if (d < 45) { passer(Boss::APPROCHE, 0); signaux.push_back({e.numero, "entity::AI_NEW_THREAT"}); b.attente = hasard(0.8f, 1.6f); }
        break;
    case Boss::APPROCHE: {
        b.attente -= dt;
        if (b.attente <= 0 && dy < 6) {
            std::vector<int> l;
            for (size_t k = 0; k < f->attaques.size(); k++) {
                const Attaque& x = f->attaques[k];
                if (tourelle && x.genre != Attaque::TIR && x.genre != Attaque::PHARE && x.genre != Attaque::ZERO) continue;
                const bool special = x.genre == Attaque::PHARE || x.genre == Attaque::CONE || x.genre == Attaque::ZERO;
                if (special && (!e.instance || (x.genre == Attaque::ZERO && b.recharge > 0))) continue;
                if (d < x.de || d > x.a || (dy > 2.2f && x.genre != Attaque::TIR && !special)) continue;
                Impact i;
                if ((x.genre == Attaque::TIR || x.genre == Attaque::CHARGE || x.genre == Attaque::PHARE) && terrain->collision.rayon(a.pieds + V3{0, 1.4f, 0}, ecart, std::max(0.1f, norme(ecart) - 0.5f), i)) continue;
                l.push_back(int(k));
            }
            if (!l.empty()) {
                b.choix = l[size_t(hasard(0, float(l.size()) - 0.01f))];
                b.faits = 0;
                const Attaque& x = f->attaques[size_t(b.choix)];
                const float s = *x.annonce ? duree_de(x.annonce, 0.8f) : 0;
                passer(Boss::ANNONCE, std::max(s, 0.35f));
                if (x.genre >= Attaque::PHARE) {                    // l'éclair de ses mains part 1,75 s après ; l'explosion se charge quatre secondes
                    b.sert = x.genre; b.dedans = false; b.brulure = 0;
                    b.duree = x.genre == Attaque::ZERO ? 4 : 1.75f;
                    machine.appeler(e.instance, x.genre == Attaque::PHARE ? "shocker_lighthouse_going_into_service(" : x.genre == Attaque::CONE ? "shocker_cone_going_into_service(" : "shocker_groundzero_going_into_service(");
                    if (x.genre == Attaque::ZERO) { b.recharge = hasard(16, 24); const V3 c = a.pieds + V3{0, 1, 0}; machine.appeler(e.instance, "shocker_groundzero_frame_advance_prep(", {mot(c.x), mot(c.y), mot(c.z), mot(4)}); }
                    geste(x.annonce, x.genre == Attaque::ZERO, 0.12f);
                    break;
                }
                if (x.genre == Attaque::TIR) if (const char* c = etincelles(*f, false).charge; *c) eclater(c, a.pieds + V3{0, 1.3f, 0} + a.avant * 0.6f, a.avant, 0, 1.75f - b.duree);
                if (s > 0) geste(x.annonce, false, 0.12f);
                else geste(f->debout, true, 0.15f);
                break;
            }
        }
        // Il tient sa distance : s'approche, recule un peu, ou tourne autour.
        V3 v;
        const float loin = std::max(f->garde, f->rayon + 1.1f);
        if (d > loin + 1 || b.attente <= 0) v = u * (d > loin + 6 ? f->course : std::max(f->marche, f->course * 0.6f));
        else if (d < loin - 2.5f && f->garde > 6) v = u * (-f->course * 0.55f);
        else if (f->garde > 6) v = V3{u.z, 0, -u.x} * (float(b.cote) * f->marche * 0.7f);
        if (d < f->rayon + 0.9f && scal(v, u) > 0) v = {};
        if (tourelle || tenu(v)) v = {};
        const float l = norme(v);
        if (l > 0.1f) {
            if (!(f->vol > 0 ? glisser(a.pieds, v, f->rayon, *terrain, dt) : pas(a.pieds, v, f->rayon * 0.8f, *terrain, dt))) b.cote = -b.cote;
            pivoter(a.avant, scal(v, u) > -0.1f && d > loin + 6 ? unite(v) : u, 7 * dt);
            geste(f->pas, true, 0.18f, borner(l / std::max(1.f, f->course), 0.6f, 1.5f));
        } else { pivoter(a.avant, u, 6 * dt); geste(f->debout, true, 0.25f); }
        break;
    }
    case Boss::ANNONCE:                                  // il vise jusqu'à un cinquième de seconde avant de partir
        if (b.depuis < b.duree - 0.2f) { pivoter(a.avant, u, 8 * dt); b.vise = lui; }
        if (b.depuis < b.duree) break;
        b.depart = a.pieds;
        if (q.genre >= Attaque::PHARE) {
            passer(Boss::ATTAQUE, q.genre == Attaque::PHARE ? 3.6f : q.genre == Attaque::CONE ? 2.2f : 0.6f);
            b.axe = unite(b.vise + V3{0, 1, 0} - (a.pieds + V3{0, 1.3f, 0}));
            geste(q.geste, true, 0.1f);
            break;
        }
        passer(Boss::ATTAQUE, q.genre == Attaque::CHARGE ? (std::max(12.f, d) + 7) / q.vitesse : q.genre == Attaque::BOND ? borner(norme(a_plat(b.vise - a.pieds)) / std::max(1.f, q.vitesse), 0.45f, 1.4f) : duree_de(q.geste, 0.8f));
        geste(q.geste, q.genre == Attaque::CHARGE || q.genre == Attaque::BOND || (q.genre == Attaque::MELEE && q.tirs > 1), 0.1f);
        if (q.genre == Attaque::MELEE && q.tirs > 1) b.duree *= float(q.tirs);      // il tourne plusieurs fois
        break;
    case Boss::ATTAQUE: {
        const auto coup = a.modele->porte.find(q.geste);
        const float quand = coup != a.modele->porte.end() ? coup->second : b.duree * 0.45f;
        if (q.genre == Attaque::MELEE) {
            const bool tourne = q.tirs > 1;
            if (!tourne && b.depuis < quand - 0.15f) pivoter(a.avant, u, 6 * dt);
            if (q.vitesse > 0 && b.depuis < (tourne ? b.duree : quand) && d > f->rayon + 0.8f) pas(a.pieds, (tourne ? u : a.avant) * q.vitesse, f->rayon * 0.8f, *terrain, dt);
            if (!b.porte && b.depuis >= (tourne ? 0.1f : quand)) {
                const bool atteint = d < q.portee && dy < 1.8f && (tourne || scal(a.avant, u) > 0.35f);
                if (atteint) toucher(q, u);
                if (atteint || !tourne) b.porte = true;
            }
        } else if (q.genre == Attaque::TIR) {
            if (!b.porte && b.depuis >= quand) {
                const V3 main = a.pieds + V3{0, f->vol > 0 ? 0.2f : 1.35f, 0} + a.avant * (f->rayon + 0.4f), but = b.vise + V3{0, 1, 0};
                Tir t{main, unite(but - main) * q.vitesse, 3, q.portee * 0.35f, degats_de(q), q.projette, e.numero, {f->feu[0], f->feu[1], f->feu[2], f->feu[3]}};
                const Etincelles& z = etincelles(*f, f->modele == std::string("CALYPSO") && ++sorts_ % 2 == 0);
                t.vol = z.vol; t.impact = z.impact;
                t.n = ++tirs_partis_;
                if (*z.bouche) eclater(z.bouche, main, t.v);
                if (tirs_.size() < 24) tirs_.push_back(t);
                b.porte = true;
                if (++b.faits < q.tirs) { passer(Boss::ANNONCE, 0.35f); break; }
            }
        } else if (q.genre == Attaque::ZERO) {           // une sphère qui grandit : un mur entre nous en protège
            const V3 c = a.pieds + V3{0, 1, 0}, e2 = lui + V3{0, 1, 0} - c;
            const float r = std::max(0.2f, std::min(1.f, b.depuis / b.duree) * q.portee);
            machine.appeler(e.instance, "shocker_groundzero_frame_advance_blast(", {mot(c.x), mot(c.y), mot(c.z), mot(r), mot(b.duree)});
            Impact i;
            if (!b.porte && norme(e2) < r) { b.porte = true; if (!terrain->collision.rayon(c, unite(e2), std::max(0.1f, norme(e2) - 0.4f), i)) toucher(q, u); }
        } else if (q.genre == Attaque::PHARE || q.genre == Attaque::CONE) {      // il suit le joueur, moins vite que celui-ci ne court
            const bool cone = q.genre == Attaque::CONE;
            const V3 c = a.pieds + V3{0, 1.3f, 0}, vers = lui + V3{0, 1, 0} - c, but = unite(vers);
            const float ecart_ = std::acos(borner(scal(b.axe, but), -1, 1));
            if (ecart_ > 0.001f) b.axe = unite(b.axe + (but - b.axe) * std::min(1.f, q.vitesse * dt / ecart_));
            pivoter(a.avant, unite(a_plat(b.axe)), 8 * dt);
            float loin = q.portee;
            Impact i;
            if (terrain->collision.rayon(c, b.axe, loin, i)) loin = std::max(1.f, norme(i.point - c));
            const float le = scal(vers, b.axe), travers = norme(vers - b.axe * le);
            b.dedans = le > 0 && le < loin + 0.5f && travers < (cone ? 0.5f + le * 0.4f : 0.75f);
            b.brulure -= dt;
            if (b.dedans && b.brulure <= 0) { b.brulure = 0.5f; if (autre) combat->blesser(*autre, q.degats, b.axe, false); else combat->chocs.push_back({degats_de(q), unite(a_plat(b.axe)), cone}); }
            const V3 o = c + b.axe * 0.7f, l = b.axe * std::max(0.5f, loin - 0.7f);
            machine.appeler(e.instance, cone ? "shocker_cone_frame_advance(" : "shocker_lighthouse_frame_advance(", {mot(o.x), mot(o.y), mot(o.z), mot(l.x), mot(l.y), mot(l.z), mot(0.35f), mot(b.dedans ? 1.f : 0.f)});
        } else if (q.genre == Attaque::ONDE) {           // l'onde part du sol et s'élargit
            const float t = b.depuis - quand;
            if (!b.porte && t >= 0) {
                if (t < dt * 1.5f) if (const char* o = etincelles(*f, false).onde; *o) eclater(o, a.pieds + V3{0, 1, 0} + a.avant, a.avant);
                const float r = t * q.vitesse;
                if (r > d) { b.porte = true; if (dy < 0.5f && etat_ != Joueur::AIR && etat_ != Joueur::FIL && etat_ != Joueur::MUR) toucher(q, u); }
                if (r > q.portee) b.porte = true;
                for (int k = 0; k < 10; k++) { const float w = float(k) * 0.6283f; if (r < q.portee && tirs_.size() < 40) tirs_.push_back({a.pieds + V3{std::sin(w) * r, 0.25f, std::cos(w) * r}, {}, 0.03f, 0.45f, 0, false, 0, {230, 220, 190, 160}}); }
            }
        } else if (q.genre == Attaque::CHARGE) {
            const V3 vise = unite(a_plat(b.vise - b.depart));
            if (norme(a.pieds - b.depart) < 1.5f) a.avant = vise;
            else if (!b.porte && d > 5) pivoter(a.avant, u, 0.7f * dt);      // il corrige à peine sa course
            const bool libre = pas(a.pieds, a.avant * q.vitesse, f->rayon * 0.8f, *terrain, dt);
            if (!b.porte && d < q.portee && dy < 1.7f) { b.porte = true; toucher(q, a.avant); b.duree = std::min(b.duree, b.depuis + 0.35f); }
            if (!libre && b.depuis > 0.15f) { b.cumul = 0; passer(Boss::ETOURDI, q.etourdi); break; }
        } else {                                         // BOND : une parabole jusqu'où le joueur se tenait
            const float k = borner(b.depuis / b.duree, 0, 1), haut = 1.2f + 0.18f * norme(a_plat(b.vise - b.depart));
            const V3 avant = a.pieds;
            V3 x = b.depart + (b.vise - b.depart) * k;
            x.y += 4 * haut * k * (1 - k);
            Impact i;
            const V3 h = a_plat(x - avant);
            if (norme(h) > 0.001f && terrain->collision.rayon(avant + V3{0, 0.9f, 0}, h, norme(h) + f->rayon, i)) { x.x = avant.x; x.z = avant.z; }
            a.pieds = x;
            if (k >= 1) {
                if (terrain->sol(a.pieds + V3{0, 1.5f, 0}, 6, i)) a.pieds = i.point;
                if (norme(a_plat(lui - a.pieds)) < q.portee && std::fabs(lui.y - a.pieds.y) < 1.3f) toucher(q, u);
            }
        }
        if (b.etat != Boss::ATTAQUE || b.depuis < b.duree) break;
        b.cumul = 0;
        if (q.genre == Attaque::CHARGE) { passer(Boss::RECUPERE, std::max(0.9f, duree_de(q.fin, 0.9f))); geste(q.fin, false, 0.1f); }
        else { passer(Boss::RECUPERE, std::max(q.etourdi, duree_de(q.fin, 0.4f))); if (*q.fin) geste(q.fin, false, 0.1f); else geste(f->debout, true, 0.3f); }
        break;
    }
    case Boss::RECUPERE:                                 // le moment de riposter
        if (a.anim.fini()) geste(f->debout, true, 0.25f);
        if (b.depuis >= b.duree) { passer(Boss::APPROCHE, 0); b.attente = repos; if (hasard(0, 1) < 0.5f) b.cote = -b.cote; }
        break;
    case Boss::ETOURDI:
        geste(f->vertige, true, 0.15f);
        if (b.depuis >= b.duree) { passer(Boss::APPROCHE, 0); b.attente = 0.8f; }
        break;
    case Boss::TOUCHE:
        if (b.depuis <= dt) geste(f->touche, false, 0.05f);
        if (b.depuis < 0.25f) pas(a.pieds, a_plat(b.chute) * (f->armure >= 1 ? 2.4f : 0.6f), f->rayon * 0.8f, *terrain, dt);
        if (b.depuis >= b.duree) { passer(Boss::APPROCHE, 0); b.attente = std::max(b.attente, hasard(0.2f, 0.8f)); }
        break;
    case Boss::MORT: break;
    }
    // Chacun sa place.
    if (b.etat != Boss::ATTAQUE) for (const Adversaire& x : combat->groupe) {
        const V3 e2 = a_plat(a.pieds - x.pieds);
        const float l = norme(e2), voulu = f->rayon * 2 + 0.5f;
        if (x.id == e.numero || !x.debout() || x.cache || l > voulu || std::fabs(a.pieds.y - x.pieds.y) > 2) continue;
        const V3 v = (l > 0.05f ? e2 * (1 / l) : V3{std::sin(float(e.numero)), 0, std::cos(float(e.numero))}) * (voulu - l) * 3;
        if (f->vol > 0) glisser(a.pieds, v, f->rayon * 0.6f, *terrain, dt); else pas(a.pieds, v, f->rayon * 0.7f, *terrain, dt);
    }
    // Il ne passe pas à travers le joueur.
    if (b.etat != Boss::ATTAQUE && d < f->rayon + 0.6f && dy < 1.8f) pas(a.pieds, u * -2.f, f->rayon * 0.8f, *terrain, dt);
    if (f->vol > 0) {                                      // il flotte à hauteur du joueur, même s'il a fallu descendre de très haut
        const float h = lui.y + f->vol + 0.2f * std::sin(temps_ * 2.1f + float(e.numero % 7)) - a.pieds.y;
        glisser(a.pieds, {0, borner(h * 3, -22, 9), 0}, f->rayon * 0.6f, *terrain, dt);
    }
    a.anim.avancer(dt);
}

// Le Rhino porte son canon : le disque anime un os pour lui, « Bip01 Prop1 ».
void Monde::montrer_arme(Entite& e) {
    Acteur& a = *e.acteur;
    const auto g = gabarits_.find("ITM_RHWEAPON");
    const int os = a.modele->p.squelette.trouver("bip01 prop1");
    if (g == gabarits_.end() || os < 0 || size_t(os) >= a.corps.os.size()) return;
    M4 place = composer(a.corps.os[size_t(os)], a.repere);
    for (size_t i = 0; i < g->second.parties.size(); i++) {
        const Morceau_& q = g->second.parties[i];
        if (q.lots.empty()) continue;
        Objet y;
        y.nom = "ARME" + std::to_string(e.numero & 0xFFFFF) + "/" + std::to_string(i);
        y.lots = &q.lots; y.images = &g->second.images; y.place = place;
        y.modele = 0x5C000000u + unsigned(i);
        const V3 ou{place.m[3][0], place.m[3][1], place.m[3][2]}, r{2, 2, 2};
        y.boite.ajouter(ou - r); y.boite.ajouter(ou + r);
        vus_.insert(y.nom);
        acteurs_.push_back(y);
    }
}

bool Monde::montrer_boss(Entite& e) {
    Acteur& a = *e.acteur;
    Boss& b = *e.boss;
    const FicheBoss* f = b.fiche;
    auto racine = [&](const Acteur& x) {
        float bassin = f && f->vol > 0 ? 0 : 1;
        const std::vector<float>& t = x.anim.trame();
        for (const Squelette::Groupe& g : x.modele->p.squelette.groupes) if (g.codec == Squelette::REEL1 && g.nombre && size_t(g.decalage) < t.size()) bassin = t[size_t(g.decalage)];
        M4 m;
        const V3 L[4] = {{a.avant.z, 0, -a.avant.x}, {0, 1, 0}, a.avant, a.pieds + V3{0, bassin, 0}};
        for (int i = 0; i < 4; i++) { m.m[i][0] = L[i].x; m.m[i][1] = L[i].y; m.m[i][2] = L[i].z; }
        return m;
    };
    auto placer = [&](const Acteur& x, std::vector<M4>& l) {
        if (x.anim.trame().empty()) return;
        std::vector<M4> os;
        x.modele->p.squelette.poser(x.anim.trame().data(), os);
        const M4 r = racine(x);
        l.clear();
        for (const Marionnette::Piece& q : x.modele->pantin->pieces) l.push_back(q.os >= 0 && size_t(q.os) < os.size() ? os[size_t(q.os)] * r : r);
        if (!x.modele->pantin->tubes.empty()) { x.modele->pantin->tendre(os, r, b.fils); b.version_fils++; }
    };
    if (a.modele->second && a.modele->second->pantin) {    // les bras suivent leur maître, avec ses allures
        if (!b.second) { b.second = std::make_unique<Acteur>(); b.second->modele = a.modele->second; b.second->anim.preparer(a.modele->second->p); }
        const Animation* x = a.anim.animation();
        const std::string g = x ? majuscules(x->nom) : "";
        const char* n = g.find("RUN") != std::string::npos ? "DRRIGRUN" : g.find("WALK") != std::string::npos ? "DRRIGWALK" : "DRRIGIDL";
        b.second->anim.jouer(n, true, 0.2f);
        b.second->anim.avancer(machine.dt);
        placer(*b.second, b.pieces2);
        montrer_pantin(e, "BRAS", *a.modele->second, b.pieces2);
        if (!b.fils.empty() && !b.fils[0].indices.empty()) {
            Objet y;
            y.nom = "BRAS" + std::to_string(e.numero & 0xFFFFF) + "/tubes";
            y.lots = &b.fils; y.images = &a.modele->second->pantin->images;
            y.modele = 0x5BF00000u + (e.numero & 0xFFFF);
            y.version = b.version_fils;
            for (size_t i = 0; i < b.fils[0].sommets.size(); i += 7) y.boite.ajouter({b.fils[0].sommets[i].x, b.fils[0].sommets[i].y, b.fils[0].sommets[i].z});
            vus_.insert(y.nom);
            acteurs_.push_back(y);
        }
    }
    if (!a.modele->pantin) return false;
    placer(a, b.pieces);
    montrer_pantin(e, "PANTIN", *a.modele, b.pieces);
    return true;
}

void Monde::montrer_pantin(const Entite& e, const std::string& nom, const ModeleActeur& m, const std::vector<M4>& places) {
    for (size_t i = 0; i < places.size() && i < m.pantin->pieces.size(); i++) {
        const Marionnette::Piece& q = m.pantin->pieces[i];
        Objet y;
        y.nom = nom + std::to_string(e.numero & 0xFFFFF) + "/" + std::to_string(i);
        y.lots = &q.lots; y.images = &m.pantin->images; y.place = places[i];
        y.modele = 0x5B000000u + (e.numero & 0xFFF) * 64 + unsigned(i) + (nom[0] == 'B' ? 32u : 0u);
        const V3 ou{places[i].m[3][0], places[i].m[3][1], places[i].m[3][2]}, g{q.rayon, q.rayon, q.rayon};
        y.boite.ajouter(ou - g); y.boite.ajouter(ou + g);
        vus_.insert(y.nom);
        acteurs_.push_back(y);
    }
}

void Monde::ranger_pantins() {
    for (const std::string& n : pantins_) if (!vus_.count(n)) { Objet o; o.nom = n; objets_.push_back(o); }
    pantins_.swap(vus_);
    vus_.clear();
}

void Monde::lancer_tirs(float dt) {
    for (size_t k = 0; k < montees_.size();) {
        if ((montees_[k].second -= dt) > 0) { k++; continue; }
        const uint32_t n = montees_[k].first;
        montees_.erase(montees_.begin() + long(k));
        if (Entite* e = entite(n)) { e->visible = false; e->engage = false; if (combat) combat->retirer(n); machine.signaler(n, "entity::AI_GET_IN_CAR_FINISHED"); }
    }
    avancer_armes(dt);
    brailler(dt);
    if (combat && combat->coups_recus != recus_vus_) { if (combat->coups_recus > recus_vus_) machine.signaler(heros_, "entity::DAMAGED"); recus_vus_ = combat->coups_recus; }
    if (combat) dt *= combat->lenteur();
    for (Tir& t : tirs_) {
        t.reste -= dt;
        if (t.degats <= 0) continue;
        Impact i;
        const float l = norme(t.v) * dt;
        if (terrain && l > 0 && terrain->collision.rayon(t.p, t.v, l + 0.05f, i)) { t.reste = 0; if (*t.impact) eclater(t.impact, t.p, {0, 0, 1}, 0.35f); continue; }
        t.p = t.p + t.v * dt;
        const V3 e = pieds_ + V3{0, 1, 0} - t.p;
        if (combat && norme(a_plat(e)) < 0.45f + t.rayon && std::fabs(e.y) < 1.1f + t.rayon) { combat->chocs.push_back({t.degats, unite(a_plat(t.v)), t.projette}); t.reste = 0; if (*t.impact) eclater(t.impact, t.p, {0, 0, 1}, 0.35f); }
    }
    // Le sens d'araignée des jeux d'arcade : une lueur au-dessus de la tête quand le tir arrive.
    if (arcade_.visible && std::any_of(tirs_.begin(), tirs_.end(), [&](const Tir& t) { return t.degats > 0 && t.reste > 0 && norme(t.p - pieds_) < 14; }))
        tirs_.push_back({pieds_ + V3{0, 2.1f, 0}, {}, 0.03f, 0.3f, 0, false, 0, {255, 90, 70, 255}});
    tirs_.erase(std::remove_if(tirs_.begin(), tirs_.end(), [](const Tir& t) { return t.reste <= 0; }), tirs_.end());
}

float Monde::jauge_boss(std::string& icone) const {
    if (auto o = entites_.find(jauge_objet_); jauge_objet_ && o != entites_.end()) {      // le script dit lequel montrer
        const Entite* e = &o->second;
        if (e->boss && e->boss->fiche && e->variables.count(std::string(e->boss->fiche->service) + ".START_HANGING") && e->variables.at(std::string(e->boss->fiche->service) + ".START_HANGING") > 0) return -1;      // vaincu, pendu à sa toile
        auto v = e->variables.find("HIT_POINTS"), m = e->variables.find("MAX_HIT_POINTS");
        const float plein = m != e->variables.end() && m->second > 0 ? m->second : e->boss && e->boss->fiche ? e->boss->fiche->vie : 100;
        icone = jauge_genre_ == 0 ? "doc_ock" : jauge_genre_ == 5 ? "shocker" : jauge_genre_ == 6 ? "mysterio" : jauge_genre_ == 7 ? "rhino" : "";
        return v == e->variables.end() ? 1 : std::max(0.f, std::min(1.f, v->second / std::max(1.f, plein)));
    }
    return -1;                                            // les scripts des sept combats la demandent tous (0.275) ; ailleurs, le jeu n'en montre pas
}

}  // namespace sm2

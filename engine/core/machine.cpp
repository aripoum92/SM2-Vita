#include "machine.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace sm2 {

#include "pile_natives.inc"

namespace {
constexpr int CLASSES = int(sizeof PILE_NATIVES / sizeof *PILE_NATIVES);
constexpr uint32_t PAR_IMAGE = 200000;                   // instructions d'affilée avant de juger qu'un fil tourne en rond
enum Op : uint8_t {
    ADD, ET, SI_FAUX, SAUT = 3, NATIVE, APPEL, FIL, FIL_DE, MOINS_UN, DIV, DOUBLE, EGAL, SUP_EGAL, SUP, PLUS_UN, FIN, INF_EGAL, NON = 18, INF = 20, RESTE,
    MULT, DIFFERENT, OPPOSE, INVERSE = 26, OU, RETIRE, POUSSE, RETOUR, DECALE_G, DECALE_D, RESERVE, SOUS, OU_EXCLUSIF, TEXTE_EGAL, TEXTE_DIFFERENT,
    SIGNAL_OU = 41, QUAND_DE, QUAND, UNE_FOIS_DE, UNE_FOIS, TUE_DE, SI_FAUX_GARDE, NOMBRE_TEXTE, VECTEUR_TEXTE, JOINT, TUE_LIGNEE, TUE_LIGNEE_DE,
    CASE_PILE, INDICE, CASE_MEMBRE, CASE, ATTEND_IMAGE = 63,
};
enum Genre : uint8_t { G_NOMBRE = 1, G_MOT, G_TEXTE, G_TAILLE, G_VERS, G_PILE, G_MEMBRE, G_STATIQUE, G_FONCTION, G_NATIVE, G_OBJET, G_SIGNAL = 15, G_SIGNAL_DE, G_PARTAGE };

// Ces fonctions prennent un nombre d'arguments donné par le dernier.
bool variable(uint32_t n) { return n == 30 || n == 32 || n == 61 || n == 199; }
int entier(float x) { return x != x || x > 1e9f || x < -1e9f ? 0 : int(x); }
}  // namespace

Machine::Machine(void* monde) : monde_(monde) {
    for (Octets& p : partages_) p.assign(0x10000, 0);
    textes_.push_back("");
}

const std::string& Machine::texte(uint32_t n) const {
    if ((n & 0xFF000000) == PROVISOIRE) return provisoires_[n & 15];
    const uint32_t i = n - TEXTE;
    return n >= TEXTE && i < textes_.size() ? textes_[i] : textes_[0];
}

uint32_t Machine::ecrire(std::string s) {
    auto i = index_textes_.find(s);
    if (i != index_textes_.end()) return i->second;
    textes_.push_back(s);
    return index_textes_[s] = TEXTE + uint32_t(textes_.size() - 1);
}

uint32_t Machine::provisoire(int place, std::string s) {
    if (s.size() > 255) s.resize(255);                   // les tampons du jeu font 256 octets
    provisoires_[place & 15] = std::move(s);
    return PROVISOIRE + uint32_t(place & 15);
}

// ------------------------------------------------------------------ scripts

bool Machine::charger(const std::string& nom, Vue v, bool endormi) {
    if (charge(nom)) return true;
    auto p = std::make_shared<Programme>();
    if (!p->code.lire(v) || p->code.global < 0) return false;
    const CodeScript& c = p->code;
    for (const CodeScript::Objet& o : c.objets) {
        if (o.statique > 0x100000 || o.taille > 0x100000) return false;
        p->statiques.emplace_back(o.statique, uint8_t(0));
    }
    for (const std::string& t : c.textes) p->textes.push_back(ecrire(t));
    programmes_[nom] = p;
    Octets& globale = p->statiques[size_t(c.global)];
    auto ecrit = [&](uint32_t place, uint32_t x) { if (place + 4 <= globale.size()) std::memcpy(&globale[place], &x, 4); };
    // Les instances d'abord, dans l'ordre du fichier ; puis le constructeur du script.
    for (const CodeScript::Variable& x : c.variables) {
        if (x.genre != -1 && x.genre != -2) { ecrit(x.place, x.valeur); continue; }
        if (endormi) continue;
        const CodeScript::Objet& o = c.objets[size_t(x.objet)];
        const uint32_t n = INSTANCE + prochaine_instance_++;
        instances_[n] = {p, uint16_t(x.objet), Octets(o.taille)};
        ecrit(x.place, n);
    }
    if (endormi) return true;
    for (const CodeScript::Variable& x : c.variables) {
        if ((x.genre != -1 && x.genre != -2) || x.place + 4 > globale.size()) continue;
        const uint32_t n = Vue(globale).u32(x.place);
        const auto& l = c.objets[size_t(x.objet)].fonctions;
        // Les arguments du constructeur sont poussés par un bout de code à part.
        Fil essai;
        essai.prog = p; essai.objet = uint16_t(c.global); essai.pc = x.debut;
        essai.laisser(n);
        if (x.genre == -1) for (int k = 0; k < 2000 && !essai.mort && executer(essai); k++) {}
        for (size_t k = 0; k < l.size(); k++) {
            if (l[k].signature.compare(0, c.objets[size_t(x.objet)].nom.size() + 1, c.objets[size_t(x.objet)].nom + "(") || int(l[k].parametres) != essai.sp) continue;
            Fil& f = nouveau_fil(p, uint16_t(x.objet), uint16_t(k), n, 0);
            std::memcpy(f.pile, essai.pile, size_t(essai.sp));
            f.sp = essai.sp;
            break;
        }
    }
    const auto& l = c.objets[size_t(c.global)].fonctions;
    for (size_t k = 0; k < l.size(); k++) {
        if (l[k].signature.compare(0, c.objets[size_t(c.global)].nom.size() + 1, c.objets[size_t(c.global)].nom + "(")) continue;
        Fil& f = nouveau_fil(p, uint16_t(c.global), uint16_t(k), 0, 0);
        for (uint32_t i = 0; i < l[k].parametres; i += 4) f.laisser(0.f);
        break;
    }
    return true;
}

void Machine::decharger(const std::string& nom) {
    auto i = programmes_.find(nom);
    if (i == programmes_.end()) return;
    const std::shared_ptr<Programme> garde = i->second;
    const Programme* p = garde.get();
    for (auto& f : fils_) if (f->prog.get() == p) f->mort = true;
    // Les adieux : « ~objet() » de chaque instance, puis celui du script. Ils remettent les variables partagées en ordre ; un sommeil y met fin.
    std::vector<std::pair<uint32_t, uint16_t>> partants;
    for (const auto& q : instances_) if (q.second.prog.get() == p && q.second.objet != uint16_t(garde->code.global)) partants.push_back({q.first, q.second.objet});
    partants.push_back({0, uint16_t(garde->code.global)});
    for (const auto& q : partants) {
        const auto& l = garde->code.objets[q.second].fonctions;
        for (size_t k = 0; k < l.size(); k++) {
            if (l[k].signature.compare(0, 1, "~") || l[k].parametres != (q.first ? 4 : 0)) continue;
            Fil f;
            f.instance = q.first; f.objet = q.second; f.fonction = uint16_t(k); f.pc = l[k].debut; f.prog = garde;
            if (q.first) f.laisser(q.first);
            const bool avant = case_;
            case_ = false;
            for (uint32_t n = 0; n < PAR_IMAGE && !f.mort && executer(f); n++) {}
            case_ = avant;
        }
    }
    for (auto& f : fils_) if (f->prog.get() == p) f->mort = true;
    for (auto q = instances_.begin(); q != instances_.end();) q = q->second.prog.get() == p ? instances_.erase(q) : std::next(q);
    for (auto& a : abonnes_) a.second.erase(std::remove_if(a.second.begin(), a.second.end(), [&](const Abonnement& b) { return b.prog.get() == p; }), a.second.end());
    programmes_.erase(i);
}

bool Machine::statique(const std::string& script, size_t octet, float* v, size_t n) const {
    const auto p = programmes_.find(script);
    if (p == programmes_.end() || p->second->code.global < 0) return false;
    const Octets& o = p->second->statiques[size_t(p->second->code.global)];
    if (octet + n * 4 > o.size()) return false;
    std::memcpy(v, &o[octet], n * 4);
    return true;
}

bool Machine::lancer(const std::string& script, const std::string& debut, const std::vector<uint32_t>& mots) {
    auto i = programmes_.find(script);
    if (i == programmes_.end()) return false;
    const CodeScript& c = i->second->code;
    const auto& l = c.objets[size_t(c.global)].fonctions;
    for (size_t k = 0; k < l.size(); k++) {
        if (l[k].signature.compare(0, debut.size(), debut) || l[k].parametres != mots.size() * 4) continue;
        Fil& f = nouveau_fil(i->second, uint16_t(c.global), uint16_t(k), 0, 0);
        for (uint32_t m : mots) f.laisser(m);
        return true;
    }
    return false;
}

bool Machine::derouler(const std::string& script, const std::string& debut, const std::vector<uint32_t>& mots) {
    if (!lancer(script, debut, mots)) return false;
    Fil& f = *fils_.back();
    case_ = false;
    uint32_t n = 0;
    while (!f.mort && executer(f)) if (++n > PAR_IMAGE) { faute(f, "tourne en rond"); break; }
    case_ = false;
    return true;
}

uint32_t Machine::instancier(const std::string& script, const std::string& objet, const std::vector<uint32_t>& mots) {
    auto i = programmes_.find(script);
    if (i == programmes_.end()) return 0;
    const auto& objets = i->second->code.objets;
    for (size_t o = 0; o < objets.size(); o++) {
        if (objets[o].nom != objet) continue;
        for (size_t k = 0; k < objets[o].fonctions.size(); k++) {
            const CodeScript::Fonction& c = objets[o].fonctions[k];
            if (c.signature.compare(0, objet.size() + 1, objet + "(") || c.parametres != mots.size() * 4 + 4) continue;
            const uint32_t n = INSTANCE + prochaine_instance_++;
            instances_[n] = {i->second, uint16_t(o), Octets(objets[o].taille)};
            Fil& f = nouveau_fil(i->second, uint16_t(o), uint16_t(k), n, 0);
            f.laisser(n);                                // l'instance elle-même, puis les arguments
            for (uint32_t m : mots) f.laisser(m);
            return n;
        }
    }
    return 0;
}

bool Machine::appeler(uint32_t instance, const std::string& debut, const std::vector<uint32_t>& mots) {
    auto i = instances_.find(instance);
    if (i == instances_.end()) return false;
    const std::shared_ptr<Programme> p = i->second.prog;
    const uint16_t o = i->second.objet;
    const auto& l = p->code.objets[o].fonctions;
    for (size_t k = 0; k < l.size(); k++) {
        if (l[k].signature.compare(0, debut.size(), debut) || l[k].parametres != mots.size() * 4 + 4) continue;
        Fil& f = nouveau_fil(p, o, uint16_t(k), instance, 0);
        f.laisser(instance);
        for (uint32_t m : mots) f.laisser(m);
        return true;
    }
    return false;
}

bool Machine::demander(uint32_t instance, const std::string& debut, const std::vector<uint32_t>& mots, uint32_t& rendu) {
    if (!appeler(instance, debut, mots)) return false;
    Fil& f = *fils_.back();
    const bool avant = case_;
    uint32_t n = 0;
    case_ = false;
    while (!f.mort && executer(f)) if (++n > PAR_IMAGE) { faute(f, "tourne en rond"); break; }
    case_ = avant;
    const bool fini = f.mort && f.sp >= 4;
    if (fini) std::memcpy(&rendu, f.pile + f.sp - 4, 4);
    f.mort = true;
    return fini;
}

void Machine::desabonner(uint32_t objet, const std::string& signature) {
    for (auto a = abonnes_.lower_bound({objet, 0}); a != abonnes_.end() && a->first.first == objet;) {
        auto& l = a->second;
        l.erase(std::remove_if(l.begin(), l.end(), [&](const Abonnement& b) { const auto* f = b.prog->code.fonction(b.objet, b.fonction); return f && f->signature == signature; }), l.end());
        a = l.empty() ? abonnes_.erase(a) : std::next(a);
    }
}

void Machine::detruire(uint32_t instance) {
    std::vector<uint32_t> liste;
    for (auto& f : fils_) if (!f->mort && f->instance == instance) { f->mort = true; liste.push_back(f->numero); }
    for (size_t i = 0; i < liste.size(); i++)
        for (auto& f : fils_) if (!f->mort && f->parent == liste[i]) { f->mort = true; liste.push_back(f->numero); }
    for (auto a = abonnes_.begin(); a != abonnes_.end();) {
        auto& l = a->second;
        l.erase(std::remove_if(l.begin(), l.end(), [&](const Abonnement& b) { return b.instance == instance; }), l.end());
        a = l.empty() ? abonnes_.erase(a) : std::next(a);
    }
    instances_.erase(instance);
}

// ------------------------------------------------------------------ fils

Fil& Machine::nouveau_fil(std::shared_ptr<Programme> p, uint16_t objet, uint16_t fonction, uint32_t instance, uint32_t parent) {
    fils_.push_back(std::make_unique<Fil>());
    Fil& f = *fils_.back();
    f.numero = prochain_fil_++;
    f.parent = parent; f.instance = instance; f.objet = objet; f.fonction = fonction;
    f.pc = p->code.objets[objet].fonctions[fonction].debut;
    f.prog = std::move(p);
    return f;
}

void Machine::avancer(float d) {
    dt = d;
    // Un fil créé pendant l'image tourne dès cette image, comme dans le jeu. Le vecteur peut donc grandir en route.
    for (size_t i = 0; i < fils_.size(); i++) {
        Fil& f = *fils_[i];
        case_ = false;
        uint32_t n = 0;
        while (!f.mort && executer(f)) if (++n > PAR_IMAGE) { faute(f, "tourne en rond"); break; }
        if (f.condamne) f.mort = true;
        executees += n;
    }
    fils_.erase(std::remove_if(fils_.begin(), fils_.end(), [](const std::unique_ptr<Fil>& f) { return f->mort; }), fils_.end());
}

bool Machine::faute(Fil& f, const char* quoi) {
    f.mort = true;
    fautes++;
    char t[200];
    const CodeScript& c = f.prog->code;
    std::snprintf(t, sizeof t, "%s : %s, vers %X, dans %s", c.nom.c_str(), quoi, f.pc, c.objets[f.objet].fonctions[f.fonction].signature.c_str());
    derniere_faute = t;
    return false;
}

int Machine::fils_nommes(const std::string& fonction) const {
    int n = 0;
    for (const auto& f : fils_) n += !f->mort && f->prog && f->prog->code.objets[f->objet].fonctions[f->fonction].signature == fonction;
    return n;
}

std::vector<std::string> Machine::attentes(const std::string& script) const {
    std::vector<std::string> l;
    char t[200];
    for (const auto& f : fils_) {
        if (f->mort || !f->prog || f->prog->code.nom != script) continue;
        const CodeScript& c = f->prog->code;
        std::snprintf(t, sizeof t, "%s @%X", c.objets[f->objet].fonctions[f->fonction].signature.c_str(), f->pc);
        l.push_back(t);
    }
    return l;
}

void Machine::tuer(uint32_t instance, const Programme& p, uint16_t objet, uint16_t fonction, bool enfants, Fil* soi) {
    // Avec les enfants (opérations 51 et 52), le fil qui l'ordonne est épargné s'il joue lui-même cette fonction ; s'il n'en est qu'un
    // descendant, il s'arrête à sa prochaine pause (lu en 0x0041D3FC).
    std::vector<uint32_t> liste;
    for (auto& f : fils_)
        if (!f->mort && !(enfants && f.get() == soi) && f->prog.get() == &p && f->instance == instance && f->objet == objet && f->fonction == fonction) { f->mort = true; liste.push_back(f->numero); }
    for (size_t i = 0; enfants && i < liste.size(); i++)
        for (auto& f : fils_) if (!f->mort && f->parent == liste[i]) { if (f.get() == soi) { f->condamne = true; continue; } f->mort = true; liste.push_back(f->numero); }
}

void Machine::copier(Fil& vers, Fil& de, uint32_t n) {
    std::memcpy(vers.pile, de.pile + de.sp - int(n), n);
    vers.sp = int(n);
    de.sp -= int(n);
}

// ------------------------------------------------------------------ signaux

void Machine::abonner(Fil& f, uint32_t signal, uint32_t instance, uint16_t objet, uint16_t fonction, uint32_t n, bool unique) {
    const uint32_t k = signal - SIGNAL;
    if (signal < SIGNAL || k >= signaux_.size()) return;
    Abonnement a;
    a.prog = f.prog; a.instance = instance; a.objet = objet; a.fonction = fonction; a.unique = unique;
    a.arguments.assign(f.pile + f.sp, f.pile + f.sp + n);
    a.fait = std::make_shared<bool>(false);
    for (const auto& s : signaux_[k].de) abonnes_[s].push_back(a);
}

bool Machine::signaler(uint32_t objet, const std::string& signal) {
    auto t = index_textes_.find(signal);
    if (t == index_textes_.end()) return false;
    auto i = abonnes_.find({objet, t->second});
    if (i == abonnes_.end()) return false;
    std::vector<Abonnement> l;
    l.swap(i->second);
    for (Abonnement& a : l) {
        if (*a.fait) continue;
        Fil& f = nouveau_fil(a.prog, a.objet, a.fonction, a.instance, 0);
        if (!a.arguments.empty()) std::memcpy(f.pile, a.arguments.data(), a.arguments.size());
        f.sp = int(a.arguments.size());
        if (a.unique) *a.fait = true;
        else i->second.push_back(a);
    }
    if (i->second.empty()) abonnes_.erase(i);
    return !l.empty();
}

void Machine::oublier(uint32_t objet) {
    for (auto i = abonnes_.lower_bound({objet, 0}); i != abonnes_.end() && i->first.first == objet;) i = abonnes_.erase(i);
}

// ------------------------------------------------------------------ instructions

Machine::Adresse Machine::adresse(Fil& f, const CodeScript::Instruction& i) {
    if (i.genre == G_STATIQUE && i.a < f.prog->statiques.size()) {
        Octets& o = f.prog->statiques[i.a];
        if (i.b < o.size()) return {o.data() + i.b, o.size() - i.b};
    }
    if (i.genre == G_PARTAGE) return {partages_[i.b & 1].data() + i.a, partages_[i.b & 1].size() - i.a};
    if (i.genre == G_MEMBRE) {
        auto q = instances_.find(f.prendre());
        const int d = int16_t(i.a);
        if (q != instances_.end() && d >= 0 && size_t(d) < q->second.donnees.size()) return {q->second.donnees.data() + d, q->second.donnees.size() - size_t(d)};
    }
    return {};
}

bool Machine::executer(Fil& f) {
    CodeScript::Instruction i;
    const CodeScript& c = f.prog->code;
    if (!c.instruction(f.pc, uint32_t(c.code.size()), i)) return faute(f, "instruction illisible");
    const uint32_t ici = f.pc;
    const int d = int16_t(i.a), z = i.taille;
    const uint32_t bits = uint32_t(i.a) << 16 | i.b;
    float nombre;
    std::memcpy(&nombre, &bits, 4);
    if (f.sp < 0 || f.sp > Fil::PILE - 64 || f.sp & 3) return faute(f, "pile hors limites");
    f.pc = i.suite;
    const CodeScript::Instruction avant = avant_;
    avant_ = i;
    auto sommet = [&]() -> float& { return *reinterpret_cast<float*>(f.pile + std::max(4, f.sp) - 4); };
    auto calcul = [&](auto op) {
        if (i.genre == G_NOMBRE) { sommet() = op(sommet(), nombre); return true; }
        const float b = f.nombre();
        if (f.sp < 4) return faute(f, "pile vide");
        sommet() = op(sommet(), b);
        return true;
    };
    const CodeScript::Fonction* g = nullptr;
    if (i.genre == G_FONCTION && !(g = c.fonction(i.a, i.b))) return faute(f, "fonction absente");
    const bool nomme = i.op == APPEL || i.op == FIL || i.op == FIL_DE || (i.op >= QUAND_DE && i.op <= UNE_FOIS);
    if (nomme && !g) return faute(f, "fonction attendue");

    switch (i.op) {
    case ADD: return calcul([](float a, float b) { return a + b; });
    case SOUS: return calcul([](float a, float b) { return a - b; });
    case MULT: return calcul([](float a, float b) { return a * b; });
    case DIV: return calcul([](float a, float b) { return b != 0 ? a / b : 0; });
    case RESTE: return calcul([](float a, float b) { const int y = entier(b); return y ? float(entier(a) % y) : 0.f; });
    case EGAL: case DIFFERENT: {
        // Les objets et les nombres se comparent de la même façon : à l'identique, ou comme des flottants.
        if (f.sp < 8) return faute(f, "pile vide");
        const uint32_t b = f.prendre(), a = f.prendre();
        float x, y;
        std::memcpy(&x, &a, 4); std::memcpy(&y, &b, 4);
        f.laisser((a == b || x == y) == (i.op == EGAL) ? 1.f : 0.f);
        return true;
    }
    case SUP_EGAL: return calcul([](float a, float b) { return a >= b ? 1.f : 0.f; });
    case SUP: return calcul([](float a, float b) { return a > b ? 1.f : 0.f; });
    case INF_EGAL: return calcul([](float a, float b) { return a <= b ? 1.f : 0.f; });
    case INF: return calcul([](float a, float b) { return a < b ? 1.f : 0.f; });
    case ET: return calcul([](float a, float b) { return float(entier(a) & entier(b)); });
    case OU: return calcul([](float a, float b) { return float(entier(a) | entier(b)); });
    case OU_EXCLUSIF: return calcul([](float a, float b) { return float(entier(a) ^ entier(b)); });
    case DECALE_G: return calcul([](float a, float b) { return float(int(unsigned(entier(a)) << (entier(b) & 31))); });
    case DECALE_D: return calcul([](float a, float b) { return float(entier(a) >> (entier(b) & 31)); });
    case MOINS_UN: sommet() -= 1; return true;
    case PLUS_UN: sommet() += 1; return true;
    case OPPOSE: sommet() = -sommet(); return true;
    case INVERSE: sommet() = float(~entier(sommet())); return true;
    case NON: { const uint32_t v = f.prendre(); f.laisser(v << 1 ? 0.f : 1.f); return true; }      // zéro, ou objet absent
    case SI_FAUX: if (!(f.prendre() << 1)) f.pc = uint32_t(int(i.suite) + d); return true;
    case SI_FAUX_GARDE: { const uint32_t v = f.prendre(); f.sp += 4; if (!(v << 1)) f.pc = uint32_t(int(i.suite) + d); return true; }
    case SAUT: f.pc = uint32_t(int(i.suite) + d); return true;
    case RESERVE:
        if (f.sp + d < 0 || f.sp + d > Fil::PILE - 64) return faute(f, "réserve hors limites");
        f.sp += d;
        return true;
    case RETOUR:
        if (f.retours.empty()) { f.mort = true; return false; }
        f.pc = f.retours.back();
        f.retours.pop_back();
        return true;
    case ATTEND_IMAGE: return false;

    case DOUBLE:
        if (i.genre == 0) {
            if (f.sp < z) return faute(f, "pile vide");
            std::memmove(f.pile + f.sp, f.pile + f.sp - z, size_t(z));
            f.sp += z;
            return true;
        }
        [[fallthrough]];                                 // recopie le sommet sans le retirer
    case RETIRE: {
        int n = z;
        const bool en_case = case_;
        if (en_case) { n = int(pas_); case_ = false; }
        if (i.genre == 0) { f.sp -= n; return f.sp >= 0 || faute(f, "pile vide"); }
        const long saut = en_case ? long(entier(indice_)) * n : 0;
        if (i.genre == G_PILE) {
            const long v = f.sp + d + saut;
            if (v < 0 || v + n > Fil::PILE || f.sp < n) return faute(f, "rangement hors de la pile");
            std::memmove(f.pile + v, f.pile + f.sp - n, size_t(n));
        } else {
            const Adresse a = adresse(f, i);
            if (f.sp < n) return faute(f, "pile vide");
            if (!a.d || saut < 0 || size_t(saut) + size_t(n) > a.n) return faute(f, "rangement hors de l'objet");
            std::memcpy(a.d + saut, f.pile + f.sp - n, size_t(n));
        }
        if (i.op == RETIRE) f.sp -= n;
        return true;
    }
    case POUSSE:
        switch (i.genre) {
        case G_NOMBRE: f.laisser(nombre); return true;
        case G_TEXTE: f.laisser(i.a < f.prog->textes.size() ? f.prog->textes[i.a] : uint32_t(TEXTE)); return true;
        case G_PILE:
            if (f.sp + d < 0 || f.sp + d + z > Fil::PILE) return faute(f, "lecture hors de la pile");
            std::memmove(f.pile + f.sp, f.pile + f.sp + d, size_t(z));
            f.sp += z;
            return true;
        case G_OBJET: {                                  // un objet du moteur connu par son nom : HERO, CONTROLLER_1, NULL...
            const std::string& nom = i.b < c.textes.size() ? c.textes[i.b] : textes_[0];
            f.laisser(nom == "NULL" ? 0u : ecrire(nom));
            return true;
        }
        case G_SIGNAL: case G_SIGNAL_DE: {
            const std::pair<uint32_t, uint32_t> s{i.genre == G_SIGNAL_DE ? f.prendre() : 0u, i.a < f.prog->textes.size() ? f.prog->textes[i.a] : uint32_t(TEXTE)};
            uint32_t& n = index_signaux_[s];
            if (!n) { signaux_.push_back({{s}}); n = SIGNAL + uint32_t(signaux_.size() - 1); }
            f.laisser(n);
            return true;
        }
        default: {
            const Adresse a = adresse(f, i);
            if (!a.d || size_t(z) > a.n) return faute(f, "lecture hors de l'objet");
            std::memcpy(f.pile + f.sp, a.d, size_t(z));
            f.sp += z;
            return true;
        }
        }
    // Cases de tableaux. L'adresse de base est l'argument de l'instruction d'avant, qui a poussé la case 0 pour rien.
    case INDICE: indice_ = f.nombre(); pas_ = uint32_t(d); case_ = true; return true;
    case CASE: case CASE_PILE: {
        const int n = d;
        if (n <= 0 || f.sp < n + 4) return faute(f, "case hors limites");
        f.sp -= n;
        const long k = long(entier(f.nombre())) * n;
        if (i.op == CASE_PILE) {
            const long v = f.sp + int16_t(avant.a) + n + k;
            if (v < 0 || v + n > Fil::PILE) return faute(f, "case hors de la pile");
            std::memmove(f.pile + f.sp, f.pile + v, size_t(n));
        } else {
            const Adresse a = avant.genre == G_MEMBRE ? Adresse() : adresse(f, avant);
            if (!a.d || k < 0 || size_t(k) + size_t(n) > a.n) return faute(f, "case hors de l'objet");
            std::memcpy(f.pile + f.sp, a.d + k, size_t(n));
        }
        f.sp += n;
        return true;
    }
    case CASE_MEMBRE: {                                  // [indice][place du tableau][instance]
        if (f.sp < 12 || d <= 0) return faute(f, "case hors limites");
        auto q = instances_.find(f.prendre());
        const long base = entier(f.nombre()), k = base + long(entier(f.nombre())) * d;
        if (q == instances_.end() || k < 0 || size_t(k) + size_t(d) > q->second.donnees.size()) return faute(f, "case hors de l'instance");
        std::memcpy(f.pile + f.sp, q->second.donnees.data() + k, size_t(d));
        f.sp += d;
        return true;
    }

    case APPEL:
        if (f.retours.size() > 200) return faute(f, "trop d'appels");
        f.retours.push_back(f.pc);
        f.pc = g->debut;
        return true;
    case FIL: case FIL_DE: {
        const uint32_t instance = i.op == FIL_DE ? f.prendre() : f.instance;
        if (f.sp < int(g->parametres)) return faute(f, "pile vide");
        Fil& n = nouveau_fil(f.prog, i.a, i.b, instances_.count(instance) ? instance : 0, f.numero);
        copier(n, f, g->parametres);
        return true;
    }
    case FIN: case TUE_DE: case TUE_LIGNEE: case TUE_LIGNEE_DE: {
        if (i.genre != G_FONCTION) { f.mort = true; return false; }
        const uint32_t instance = i.op == TUE_DE || i.op == TUE_LIGNEE_DE ? f.prendre() : f.instance;
        tuer(instances_.count(instance) ? instance : 0, *f.prog, i.a, i.b, i.op == TUE_LIGNEE || i.op == TUE_LIGNEE_DE, &f);
        return !f.mort;
    }
    case QUAND_DE: case QUAND: case UNE_FOIS_DE: case UNE_FOIS: {
        const uint32_t instance = i.op == QUAND_DE || i.op == UNE_FOIS_DE ? f.prendre() : f.instance;
        if (f.sp < int(g->parametres) + 4) return faute(f, "pile vide");
        f.sp -= int(g->parametres);
        uint32_t signal;
        std::memcpy(&signal, f.pile + f.sp - 4, 4);
        abonner(f, signal, instances_.count(instance) ? instance : 0, i.a, i.b, g->parametres, i.op >= UNE_FOIS_DE);
        f.sp -= 4;
        return true;
    }
    case SIGNAL_OU: {
        const uint32_t b = f.prendre() - SIGNAL, a = f.prendre() - SIGNAL;
        Signal s;
        for (uint32_t k : {a, b}) if (k < signaux_.size()) s.de.insert(s.de.end(), signaux_[k].de.begin(), signaux_[k].de.end());
        signaux_.push_back(s);
        f.laisser(uint32_t(SIGNAL + signaux_.size() - 1));
        return true;
    }

    case NOMBRE_TEXTE: { char t[24]; std::snprintf(t, sizeof t, "%d", entier(f.nombre())); f.laisser(provisoire(d, t)); return true; }
    case VECTEUR_TEXTE: { const V3 v = f.vecteur(); char t[96]; std::snprintf(t, sizeof t, "%.3f %.3f %.3f", double(v.x), double(v.y), double(v.z)); f.laisser(provisoire(d, t)); return true; }
    case JOINT: { const uint32_t b = f.prendre(), a = f.prendre(); f.laisser(provisoire(d, texte(a) + texte(b))); return true; }
    case TEXTE_EGAL: case TEXTE_DIFFERENT: { const uint32_t b = f.prendre(), a = f.prendre(); f.laisser((texte(a) == texte(b)) == (i.op == TEXTE_EGAL) ? 1.f : 0.f); return true; }

    case NATIVE: {
        const uint32_t n = uint32_t(i.a) << 16 | i.b;
        const int depart = f.sp;
        const char* effet = i.a < CLASSES && size_t(i.b) * 2 + 1 < std::strlen(PILE_NATIVES[i.a]) ? PILE_NATIVES[i.a] + size_t(i.b) * 2 : nullptr;
        if (!effet) return faute(f, "fonction native inconnue");
        int prises = (effet[0] - 'a') * 4;
        const bool attend = effet[1] < 'a';
        const int laissees = (effet[1] - (attend ? 'A' : 'a')) * 4;
        if (f.sp < prises) return faute(f, "pile vide");
        if (!i.a && variable(i.b)) prises += std::min(std::max(0, entier(sommet())), 32) * 4;
        if (f.sp < prises) return faute(f, "pile vide");
        auto q = natives_.find(n);
        if (q != natives_.end()) {
            if (q->second(*this, f, monde_)) {
                f.reprise = false; f.compte = 0;
                return f.sp == depart - prises + laissees || faute(f, "fonction native qui dérègle la pile");
            }
        } else {
            if (!f.reprise) manquantes[n]++;
            if (!attend || f.reprise) {                  // celles qui attendent rendent la main une image
                f.reprise = false;
                f.sp = depart - prises;
                std::memset(f.pile + f.sp, 0, size_t(laissees));
                f.sp += laissees;
                return true;
            }
        }
        f.sp = depart;
        f.pc = ici;
        f.reprise = true;
        return false;
    }
    default: return faute(f, "opération inconnue");
    }
}

}  // namespace sm2

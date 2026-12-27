#include "script.hpp"
#include <algorithm>

namespace sm2 {

namespace {
constexpr size_t CODE = 0x68;

// Chaîne précédée de sa longueur (zéro final compris), complétée à quatre octets. Rend la position suivante, ou 0.
size_t chaine(Vue v, size_t p, std::string& s) {
    const uint32_t n = v.u32(p);
    if (!n || n >= 512 || !v.contient(p + 4, n) || v.d[p + 3 + n]) return 0;
    s = v.texte(p + 4, n);
    return s.size() == n - 1 ? p + 4 + ((n + 3) & ~3u) : 0;
}

bool lettre(uint8_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

size_t nom_objet(Vue v, size_t p, std::string& nom) {
    size_t n = 0;
    while (n < 60 && p + n < v.n && (lettre(v.d[p + n]) || (n && v.d[p + n] >= '0' && v.d[p + n] <= '9'))) n++;
    if (n < 3 || n >= 60 || !v.contient(p, 0x3C)) return 0;
    for (size_t i = n; i < 0x3C; i++) if (v.d[p + i]) return 0;             // le champ est complété par des zéros
    nom = v.texte(p, n);
    return p + ((n + 1 + 3) & ~size_t(3));
}
}  // namespace

bool CodeScript::lire(Vue v) {
    const uint32_t octets = v.u32(0x34), nb_objets = v.u32(0x40), nb_textes = v.u32(0x4C);
    if (!v.contient(CODE, octets) || nb_objets > 4096 || nb_textes > 65536) return false;
    nom = v.texte(0x10, 0x1C);
    code.assign(v.d + CODE, v.d + CODE + octets);
    objets.clear();
    textes.clear();
    variables.clear();
    global = -1;
    Objet courant;
    std::string s;
    size_t p = (CODE + octets + 3) & ~size_t(3), fin = p;
    while (p + 0x24 <= v.n) {
        Fonction f;
        f.parametres = v.u32(p + 8); f.debut = v.u32(p + 12); f.mots = v.u32(p + 16);
        const uint32_t drapeaux = v.u32(p + 28);
        const bool possible = f.mots && f.debut <= octets && f.mots <= (octets - f.debut) / 2 && drapeaux < 0x100;
        if (const size_t q = possible ? chaine(v, p + 0x20, s) : 0; q && !s.empty() && s.back() == ')' && s.find('(') != std::string::npos) {
            f.signature = s;
            f.methode = !(drapeaux & 1);
            if (objets.empty() || objets.back().nom != courant.nom) objets.push_back(courant);
            objets.back().fonctions.push_back(std::move(f));
            p = fin = q;
            continue;
        }
        // Nom sur 0x3C octets, puis les tailles. Le nom revient plus loin, dans l'instance globale : la première fois compte.
        const size_t q = nom_objet(v, p, s);
        if (q && s != courant.nom) { courant = Objet(); courant.nom = s; courant.statique = v.u32(p + 0x3C); courant.taille = v.u32(p + 0x48); courant.annoncees = v.u32(p + 0x50); }
        p = q ? q : p + 4;
    }
    // Suivent : le numéro de chaque objet, la clef du script, une place par texte, les textes, les variables, les instances.
    if (objets.size() != nb_objets || !v.contient(fin, nb_objets * 4 + 0x20 + size_t(nb_textes) * 4)) return false;
    std::vector<Objet> ranges(nb_objets);
    for (uint32_t i = 0; i < nb_objets; i++) {
        const uint32_t k = v.u32(fin + i * 4);           // place, dans le fichier, de l'objet numéro i
        if (k >= nb_objets || objets[k].nom.empty()) return false;
        if (!k) global = int(i);
        ranges[i] = std::move(objets[k]);
        objets[k].nom.clear();
    }
    objets = std::move(ranges);
    p = fin + nb_objets * 4;
    if (v.u32(p + 0x1C) != 0x0C000000) return false;
    p += 0x20 + size_t(nb_textes) * 4;
    for (uint32_t i = 0; i < nb_textes; i++) {
        if (!(p = chaine(v, p, s))) return false;
        textes.push_back(s);
    }
    for (; v.contient(p, 0x1C) && !v.u32(p) && !v.u32(p + 4) && !v.u32(p + 8); p += 0x1C) {
        Variable x;
        x.place = v.u32(p + 12); x.genre = v.lire<int32_t>(p + 16); x.valeur = v.u32(p + 20); x.objet = v.lire<int32_t>(p + 24);
        variables.push_back(x);
    }
    for (Variable& x : variables) {
        if (x.genre != -1 && x.genre != -2) continue;
        if (x.objet < 0 || uint32_t(x.objet) >= nb_objets || !(p = chaine(v, p, x.nom))) return false;
        if (x.genre == -2) continue;
        x.debut = v.u32(p + 12); x.mots = v.u32(p + 16);
        if (!(p = chaine(v, p + 0x20, s)) || s != x.nom || x.debut > octets || x.mots > (octets - x.debut) / 2) return false;
    }
    return true;
}

bool CodeScript::instruction(uint32_t place, uint32_t fin, Instruction& i) const {
    static const int8_t SUITE[18] = {0, 4, 4, 4, 2, 2, 2, 2, 4, 4, 4, 4, 0, 0, 0, 2, 2, 4};
    const Vue v(code);
    fin = std::min(fin, uint32_t(code.size()));
    if (place + 2 > fin) return false;
    const uint16_t m = v.u16(place);
    i.place = place; i.op = uint8_t(m >> 9); i.genre = m >> 4 & 31; i.taille = m & 15;
    if (i.op > 63 || i.genre > 17) return false;
    i.suite = place + 2 + uint32_t(SUITE[i.genre]);
    if (i.suite > fin) return false;
    i.a = SUITE[i.genre] ? v.u16(place + 2) : 0;
    i.b = SUITE[i.genre] == 4 ? v.u16(place + 4) : 0;
    return true;
}

const CodeScript::Fonction* CodeScript::fonction(uint16_t o, uint16_t n) const {
    return o < objets.size() && n < objets[o].fonctions.size() ? &objets[o].fonctions[n] : nullptr;
}

}  // namespace sm2

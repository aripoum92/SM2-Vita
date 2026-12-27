#include "joueur.hpp"
#include <algorithm>

namespace sm2 {

namespace {
float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float norme(V3 v) { return std::sqrt(scal(v, v)); }
V3 a_plat(V3 v) { return {v.x, 0, v.z}; }
V3 sur_le_plan(V3 v, V3 n) { return v - n * scal(v, n); }
// Rapproche une direction d'une autre à vitesse exponentielle ; passe par le côté si elles sont opposées.
V3 tourner(V3 de, V3 vers, float k) {
    if (scal(de, vers) < -0.98f) de = unite(de + vect(vers, std::fabs(vers.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0}) * 0.3f);
    return unite(de + (vers - de) * borner(k, 0, 1));
}
const char* const VERTICALES[8] = {"SMSWGVERT000", "SMSWGVERT045", "SMSWGVERT090", "SMSWGVERT135",
                                   "SMSWGVERT180", "SMSWGVERT225", "SMSWGVERT270", "SMSWGVERT315"};
constexpr float DEUX_PI = 6.2831853f;
constexpr float LANCER = 34, SPRINT_MUR = 15;            // lancer de toile et départ d'un sprint au mur, m/s ; à nous
// Tricks aériens, dans l'ordre où le magasin les vend : après un saut, puis pendant une chute.
const char* const TRICKS_SAUT[] = {"SM2TRICKJMPU2", "SM2TRICKJMPU3", "SM2TRICKJMPU4", "SM2TRICKJMPU5", "SM2TRICKJMPU4QUICK", "SM2TRICKJMPU5QUICK"};
const char* const TRICKS_CHUTE[] = {"SM2TRICKJMPD2QUICK", "SM2TRICKJMPD3QUICK", "SM2TRICKJMPD4QUICK"};
}  // namespace

const std::vector<std::string>& animations_du_joueur() {
    static const std::vector<std::string> L = [] {
        std::vector<std::string> l = {"SM2IDL", "SM2PPIDL", "SM2PPWALK", "SM2LISTEN1STRETCH", "SMWALK", "SMRUN18", "SM2SPRINT", "SMIDL2JMPCHG2", "SMJMPTWOLNCH", "SMJMPTWOFLY",
            "SMJMPTWOLND", "SMJMPTWOLNDSOFT", "SM2JMPCHGFLY", "SM2JMPCHGLND", "SM2LND2RUNHARD", "SM2LND2SPRINT", "SMJMPSPRINTLNCH", "SMJMPSPRINTFLY",
            "SMFALL", "SMFFALL", "SM2CRCHIDL", "SM2RUN2WALLCRL", "SMFALL2WALL", "SMCRLLHNF1", "SMCRLRHNF1", "TESTSMCRAWLSPRINTL", "TESTSMCRAWLSPRINTR",
            "SMJMP2WEBSWG", "TESTSMSWGBRKA1", "TESTSMSWGBRKB1", "TESTSMSWGBRKC2", "TESTSMSWGBRKD", "SMCRAWLSPRINTJMPLNCH"};
        l.insert(l.end(), VERTICALES, VERTICALES + 8);
        l.insert(l.end(), TRICKS_SAUT, TRICKS_SAUT + 6);
        l.insert(l.end(), TRICKS_CHUTE, TRICKS_CHUTE + 3);
        l.push_back("SM2FALLZIPLINE");
        return l;
    }();
    return L;
}

// ------------------------------------------------------------------ terrain

bool Terrain::dans_un_immeuble(V3 p) const {
    if (dans_une_salle(p)) return false;
    for (auto& q : immeubles)
        for (const Immeuble& b : q.second) {
            const float dx = p.x - b.base.x, dz = p.z - b.base.z, r = std::max(b.cote, b.profondeur);
            if (dx * dx + dz * dz > r * r || p.y > b.base.y + b.hauteur - 0.5f || p.y < (b.base.y < 16 ? -1 : b.base.y + 0.5f)) continue;
            const float a = b.angle * 0.01745329f, c = std::cos(a), s = std::sin(a);
            if (std::fabs(dx * c + dz * s) > b.cote / 2 - 1 || std::fabs(dz * c - dx * s) > b.profondeur / 2 - 1) continue;
            Impact i;
            // Entrée de magasin en retrait sous l'immeuble : la rue reste accessible d'un côté.
            bool libre = false;
            if (p.y < b.ouvert)
                for (float k : {-1.f, 1.f}) {
                    const float vers_x = b.cote / 2 + 1 - k * (dx * c + dz * s), vers_z = b.profondeur / 2 + 1 - k * (dz * c - dx * s);
                    libre = libre || !collision.rayon(p, {k * c, 0, k * s}, vers_x, i) || !collision.rayon(p, {-k * s, 0, k * c}, vers_z, i);
                }
            if (!libre && collision.rayon(p, {0, 1, 0}, b.base.y + b.hauteur + 6 - p.y, i)) return true;
        }
    return false;
}

// ------------------------------------------------------------------ animations

void Animateur::preparer(const Personnage& p) {
    p_ = &p;
    sortie_ = depart_ = cible_ = tampon_ = p.squelette.repos;
    for (int i = 0; i < 8; i++) verticales_[i] = p.animation(VERTICALES[i]);
}

void Animateur::fondre(float duree) {
    if (!a_ && !balance_) duree = 0;       // première pose : rien d'où partir
    depart_ = sortie_;
    reste_ = fondu_ = duree;
}

void Animateur::jouer(const char* nom, bool boucle, float fondu, float vitesse, const char* suite) {
    const Animation* a = p_->animation(nom);
    if (!a) return;
    vitesse_ = vitesse;
    if (!balance_ && (a == a_ || (b_ && a == b_)) && boucle && boucle_) return;
    const bool cadence = !balance_ && boucle && boucle_ && a_ && !b_ && !suite;   // marche, course, sprint : même phase
    const float phase = cadence && a_->duree > 0 ? t_ / a_->duree : 0;
    fondre(fondu);
    a_ = a;
    b_ = suite ? p_->animation(suite) : nullptr;
    boucle_ = boucle;
    balance_ = false;
    t_ = phase * a->duree;
}

void Animateur::balancer(float angle, float fondu) {
    if (!balance_) { fondre(fondu); angle_ = angle; t_ = 0; }
    balance_ = true;
    boucle_ = true;
    angle_ += std::remainder(angle - angle_, DEUX_PI) * 0.12f;
}

void Animateur::avancer(float dt) {
    if (!p_) return;
    const Squelette& s = p_->squelette;
    if (balance_) {
        t_ += dt;
        float a = std::fmod(angle_, DEUX_PI);
        if (a < 0) a += DEUX_PI;
        const float x = a / DEUX_PI * 8;
        const int i = int(x) % 8, j = (i + 1) % 8;
        if (verticales_[i] && verticales_[j]) {
            verticales_[i]->echantillon(s, t_, true, cible_.data());
            verticales_[j]->echantillon(s, t_, true, tampon_.data());
            s.melanger(cible_.data(), tampon_.data(), x - std::floor(x), cible_.data());
        }
    } else if (a_) {
        t_ += dt * vitesse_;
        if (boucle_ && b_) while (t_ >= a_->duree) { t_ -= a_->duree; std::swap(a_, b_); }
        else if (boucle_ && a_->duree > 0) t_ = std::fmod(t_, a_->duree);
        a_->echantillon(s, t_, boucle_ && !b_, cible_.data());
    }
    if (reste_ > 0) {
        reste_ = std::max(0.f, reste_ - dt);
        float k = 1 - reste_ / fondu_;
        s.melanger(depart_.data(), cible_.data(), k * k * (3 - 2 * k), sortie_.data());
    } else sortie_ = cible_;
    for (int r = 0; r < 2; r++) {
        const Animation* x = calque_[r];
        if (!x || force_[r] <= 0) continue;
        tampon_.resize(sortie_.size());
        calquee_.resize(sortie_.size());
        x->echantillon(s, x->duree * 0.5f, false, tampon_.data());
        s.melanger(sortie_.data(), tampon_.data(), force_[r], calquee_.data());
        for (const Squelette::Groupe& g : s.groupes)
            if (g.codec == Squelette::QUATERNION)
                for (int i = 0; i < g.nombre; i++) if (x->present(g.premier + i)) std::copy_n(calquee_.begin() + g.decalage + 4 * i, 4, sortie_.begin() + g.decalage + 4 * i);
    }
}

void Animateur::calquer(const char* nom, float dt, int rang, float fondu) {
    const Animation* x = p_ && nom && *nom ? p_->animation(nom) : nullptr;
    if (x) calque_[rang & 1] = x;
    force_[rang & 1] = borner(force_[rang & 1] + (x ? dt : -dt) / fondu, 0, 1);
}

// ------------------------------------------------------------------ mouvement

void Joueur::placer(V3 p, float cap) {
    *this = Joueur();
    pieds = sur_ = p;
    avant = avant_vu_ = {std::sin(cap), 0, std::cos(cap)};
}

void Joueur::sauter(V3 elan) {
    vitesse = elan;
    changer(AIR);
    charge_haute_ = charge > 0.35f;
    charge = 0;
    sans_mur_ = 0.35f;
    aerienne_ = nullptr;                   // choisie au premier passage dans animer()
}

void Joueur::se_redresser() {
    const V3 c = pieds + haut * 0.5f;
    haut = {0, 1, 0};
    pieds = c - V3{0, 0.9f, 0};
}

bool Joueur::place_debout(const Terrain& t, V3 p) {
    Impact i;
    return !t.collision.rayon(p + V3{0, 0.15f, 0}, {0, 1, 0}, 1.6f, i);
}

void Joueur::coller(V3 point, V3 normale) {
    accroche_ = true;
    choc_ = norme(vitesse);
    V3 elan = etat == MUR ? avant : V3{0, 1, 0} * 0.7f + unite(vitesse);
    pieds = point;
    haut = normale;
    V3 a = sur_le_plan(elan, normale);
    avant = norme(a) > 0.05f ? unite(a) : unite(sur_le_plan({0, 1, 0}, normale));
    vitesse = {};
    allure_ = 0;
    if (permis.atouts.frein_mur >= 0) elan_mur_ = SPRINT_MUR;
    changer(MUR);
}

void Joueur::detacher(V3 elan) {
    if (etat == MUR) se_redresser();
    if (etat == FIL) { pieds = centre() - V3{0, BUSTE, 0}; haut = {0, 1, 0}; }
    sauter(elan);
    sans_fil_ = 0.4f;
}

// Lancer de toile, acheté : un fil droit devant, qui l'emporte à plat tant que le bouton reste tenu.
bool Joueur::lancer_toile(const Terrain& t, V3 voulu, float cap) {
    const V3 f = norme(voulu) > 0.3f ? unite(voulu) : V3{std::sin(cap), 0, std::cos(cap)}, o = centre() + V3{0, 0.5f, 0};
    for (float el : {0.1f, 0.22f, 0.36f}) {
        const V3 d = f * std::cos(el) + V3{0, std::sin(el), 0};
        Impact i;
        if (!t.collision.rayon(o, d, 75, i) || i.distance < 12) continue;
        if (etat == MUR) se_redresser();
        attache = i.point;
        const float v = LANCER * permis.atouts.allure;
        sauter(d * v);
        charge_haute_ = false;
        tire_ = std::min(1.2f, (i.distance - 4) / v);
        aerienne_ = "SM2FALLZIPLINE"; tombe_ = true; elance_ = false;
        avant = f;
        return true;
    }
    return false;
}

void Joueur::trick() {
    const bool chute = vitesse.y < -8;
    const int n = chute ? permis.atouts.tricks_chute : permis.atouts.tricks_saut;
    if (n < 1) return;
    const int k = std::min(tricks_, n - 1);
    tricks_++;
    geste = Geste();
    geste.nom = chute ? TRICKS_CHUTE[k] : TRICKS_SAUT[k];
    geste.a_jouer = true;
    if (aerienne_ != nullptr) { aerienne_ = "SMFALL"; tombe_ = false; }
}

void Joueur::avancer(const Manette& recue, const Terrain& t, float cap, float dt) {
    dt = std::min(dt, 0.1f);
    Manette m = recue;
    if (!facile) {                         // balancement normal : une pression lance un fil, une autre le remplace, Croix le lâche
        const bool presse = recue.toile && !gachette_;
        gachette_ = recue.toile;
        fil_voulu_ = presse || (reprise_ && etat != FIL) ? 0.45f : std::max(0.f, fil_voulu_ - dt);
        if (etat != FIL) reprise_ = false;
        else reprise_ = presse;
        m.toile = etat == FIL ? !presse : fil_voulu_ > 0;
    }
    if (saut_pris) { saut_pris = m.saut; m.saut = false; }
    hors_du_mur = etat == MUR ? 0 : hors_du_mur + dt;
    if (etat != AIR) { tricks_ = 0; tire_ = 0; }
    if (tire_ > 0 && ((tire_ -= dt) <= 0 || !m.toile)) { tire_ = 0; vitesse = vitesse * 0.8f; aerienne_ = "SMFALL"; tombe_ = true; }
    depuis += dt;
    sans_mur_ = std::max(0.f, sans_mur_ - dt);
    sans_fil_ = std::max(0.f, sans_fil_ - dt);
    // Le coup porté, le manche reprend la main sans attendre la fin du geste ; bouton gardé (toile tenue, coup suivant), il le laisse finir.
    const bool repart = depuis >= geste.libre + 0.08f && !geste.boucle && !m.lacher && !m.frappe && m.x * m.x + m.y * m.y > 0.25f;
    if (etat == COMBAT && (depuis >= geste.duree || (depuis >= geste.libre && (m.saut || m.toile)) || repart)) { allure_ = repart ? 3.f : 0.f; changer(SOL); }
    const V3 devant{std::sin(cap), 0, std::cos(cap)}, droite{std::cos(cap), 0, -std::sin(cap)};
    V3 voulu = devant * m.y + droite * m.x;
    float force = norme(voulu);
    if (force > 1) { voulu = voulu * (1 / force); force = 1; }

    // Le saut se charge en gardant le bouton et part quand on le lâche.
    const bool relache = saut_avant_ && !m.saut;
    saut_tenu_ = saut_avant_;
    if (etat == SOL || etat == MUR) {
        if (m.saut) charge = std::min(1.f, charge + dt / 0.9f);
        if (relache) {
            const float k = charge > 0.18f ? charge : 0;
            if (etat == SOL) {
                V3 v = a_plat(vitesse) * (1 + 0.25f * k);
                v.y = 9.5f + 19 * k;
                sauter(v);
            } else {
                V3 v = haut * (6.5f + 7 * k) + V3{0, 8 + 15 * k, 0} + avant * (allure_ * 0.6f);
                sauter(v);
                se_redresser();
                avant = norme(a_plat(v)) > 0.5f ? unite(a_plat(v)) : avant;
            }
        }
    } else if (etat == AIR && m.saut && !saut_avant_ && tire_ <= 0) trick();
    else if (etat == FIL && permis.atouts.catapulte > 0) {
        // Saut catapulte, acheté : le bouton tenu garde la toile, qui balance d'avant en arrière ; relâché, il part vers l'avant du pivot.
        if (m.saut) charge = std::min(1.f, charge + dt / 0.9f);
        if (relache && charge > 0) {
            const float k = charge > 0.18f ? charge : 0;
            const V3 vers = a_plat(pivot - centre()), plat = a_plat(vitesse);
            const V3 d = k > 0 && norme(vers) > 1 ? unite(vers) : norme(plat) > 1 ? unite(plat) : avant;
            const V3 garde = scal(vitesse, d) > 0 ? vitesse * 1.05f : V3{};
            sauter(garde + d * (permis.atouts.saut_toile + permis.atouts.catapulte * k) + V3{0, 7 + 8 * k, 0});
            pieds = pieds + haut * BUSTE - V3{0, BUSTE, 0};
            haut = {0, 1, 0};
            avant = d;
            elance_ = true;
            sans_fil_ = 0.25f;
        }
    } else if (etat == FIL && m.saut && !saut_avant_) {
        V3 v = vitesse * 1.05f + V3{0, 7, 0};
        if (norme(a_plat(v)) > 1) v = v + unite(a_plat(v)) * permis.atouts.saut_toile;
        sauter(v);
        elance_ = true;
        sans_fil_ = 0.25f;
    }
    saut_avant_ = m.saut;

    // Toile : tenue, elle accroche ; un nouveau fil part de lui-même si on garde le bouton.
    const bool appui = m.toile && !toile_avant_ && etat != COMBAT, relance = m.toile && etat == AIR && sans_fil_ <= 0 && vitesse.y < -5;
    if (appui || relance) {
        if (appui && m.course && permis.atouts.lancer && etat != FIL && lancer_toile(t, voulu, cap)) {}
        else if (etat != FIL && tire_ <= 0 && accrocher(t, voulu, cap)) {
            if (etat == SOL) vitesse = vitesse + V3{0, 6, 0};
            if (etat == MUR) vitesse = haut * 7 + V3{0, 5, 0};
            const V3 c = centre();
            changer(FIL);
            charge = 0;
            pieds = c - haut * BUSTE;
            longueur = norme(pivot - c);
        } else sans_fil_ = 0.15f;
    }
    toile_avant_ = m.toile && etat != COMBAT;

    ecart_mur_ = {};
    if (etat == FIL)
        for (float s : {-1.f, 1.f}) {
            const V3 lat = V3{avant.z, 0, -avant.x} * s;
            Impact i;
            if (t.collision.rayon(centre(), lat, 6, i) && std::fabs(i.normale.y) < 0.4f && scal(voulu, lat) < 0.5f) ecart_mur_ = ecart_mur_ - lat * ((6 - i.distance) * 4);
        }

    // Petits pas : jamais plus de 30 cm entre deux contrôles de collision.
    const int pas = std::max(1, std::min(24, int(std::ceil(std::max(dt * 60, norme(vitesse) * dt / 0.3f)))));
    const float h = dt / float(pas);
    const V3 avant_pas = pieds;
    for (int i = 0; i < pas; i++) {
        switch (etat) {
        case SOL: au_sol(t, voulu, force, m, h); break;
        case AIR: en_l_air(t, voulu, m, h); break;
        case MUR: au_mur(t, m, cap, h); break;
        case FIL: au_fil(t, voulu, m, h); break;
        case COMBAT: au_combat(t, h); break;
        }
    }
    // En équilibre sur un objet trop pentu pour s'y tenir : on le repose à sa dernière place sûre.
    coince_ = etat == AIR && vitesse.y < -6 && norme(pieds - avant_pas) < 0.02f ? coince_ + dt : 0;
    if (coince_ > 0.5f) { const V3 s = sur_; const int n = repeches; placer(s + V3{0, 0.3f, 0}, std::atan2(avant.x, avant.z)); repeches = n; coince_ = 0; }
    // Les murs n'ont pas d'épaisseur : si un angle rare l'a laissé entrer dans un immeuble, on l'en sort.
    if (++tour_ % 8 == 0) {
        enferme_ = t.dans_un_immeuble(etat == MUR ? pieds + haut * 0.45f : centre()) ? enferme_ + 1 : 0;
        if (!enferme_ && etat == SOL && depuis > 0.5f && (pieds.y > -0.5f || t.dans_une_salle(pieds))) sur_ = pieds;
    }
    const bool au_dessus = peut_couler && pieds.y > MER - 0.6f;               // entre le quai et l'eau : il tombe encore, ou grimpe
    if (peut_couler && enferme_ < 3 && !a_l_eau && !au_dessus && pieds.y > SOUS_LA_VILLE && t.perdu(pieds)) { a_l_eau = true; changer(AIR); }
    if (a_l_eau) { vitesse = {}; pieds.y = std::max(MER - 5, pieds.y - 5 * dt); return; }
    if ((t.perdu(pieds) && !au_dessus) || enferme_ >= 3) { // tombé dans l'eau, ou enfermé
        const V3 s = sur_;
        const int n = repeches + 1;
        const float c = std::atan2(avant.x, avant.z);
        placer(s + V3{0, 1, 0}, c);
        repeches = n;
    }
    const float k = 1 - std::exp(-dt * (etat == FIL ? 9.f : 12.f));
    haut_vu_ = tourner(haut_vu_, haut, k);
    avant_vu_ = tourner(avant_vu_, avant, k);
}

void Joueur::agir(const Geste& g, V3 cap) {
    geste = g;
    geste.a_jouer = true;
    charge = 0;
    if (norme(a_plat(cap)) > 0.1f) avant = unite(a_plat(cap));
    if (etat == AIR) { aerienne_ = "SMFALL"; tombe_ = elance_ = false; return; }
    vient_d_atterrir_ = false;
    vitesse = g.elan;
    changer(COMBAT);
}

void Joueur::au_combat(const Terrain& t, float dt) {
    vitesse = depuis < geste.elan_fin ? a_plat(geste.elan) : V3{};
    haut = {0, 1, 0};
    pieds = pieds + vitesse * dt;
    for (const Collision* c : {&t.mobilier, &t.collision}) {
        V3 b = pieds + V3{0, 0.75f, 0}, n;
        if (c->repousser(b, 0.38f, n)) { pieds.x = b.x; pieds.z = b.z; }
    }
    Impact i;
    if (t.sol(pieds + V3{0, 1, 0}, 1.65f, i) && i.normale.y > 0.5f) pieds.y += borner(i.point.y - pieds.y, -9 * dt, 9 * dt);
    else { changer(AIR); tomber(); }
}

void Joueur::au_sol(const Terrain& t, V3 voulu, float force, const Manette& m, float dt) {
    float but = force < 0.05f ? 0 : force < 0.6f ? MARCHE * std::max(0.5f, force / 0.6f) : COURSE;
    if (civil()) but = std::min(but, 3.2f);
    if (m.course && force > 0.3f) but = SPRINT;
    if (charge > 0.2f) but = std::min(but, COURSE);
    allure_ += borner(but - allure_, -28 * dt, (allure_ < COURSE ? 22 : 9) * dt);
    if (force > 0.05f) avant = tourner(avant, unite(voulu), 1 - std::exp(-dt * 11));
    haut = {0, 1, 0};
    vitesse = avant * allure_;
    pieds = pieds + (vitesse + t.mobiles.portage(pieds)) * dt;   // debout sur une voiture, il avance avec elle

    contre_mur = false;
    V3 c = pieds + V3{0, 0.75f, 0}, n, avant_choc = c;
    if (t.mobilier.repousser(c, 0.3f, n) + t.mobiles.repousser(c, 0.35f, n)) {   // un lampadaire, une voiture : on glisse autour
        pieds.x += c.x - avant_choc.x; pieds.z += c.z - avant_choc.z;
        avant_choc = c = pieds + V3{0, 0.75f, 0};
    }
    if (t.collision.repousser(c, 0.38f, n)) {
        V3 d = c - avant_choc;
        pieds.x += d.x; pieds.z += d.z;
        if (std::fabs(n.y) < 0.4f) {
            const float face = -scal(avant, unite(a_plat(n)));
            contre_mur = face > 0.35f && force > 0.3f && permis.mur;
            if (face > 0.35f && force > 0.3f) pousse_ += dt; else pousse_ = 0;
            // Le disque : « colle-toi aux murs en maintenant ~counter tout en te dirigeant vers le mur ».
            if (pousse_ > 0.05f && permis.mur && m.esquive) {
                Impact i;
                pousse_ = 0;
                if (t.collision.rayon(pieds + V3{0, 1.1f, 0}, a_plat(n) * -1.f, 1.2f, i) && std::fabs(i.normale.y) < 0.4f) {
                    vitesse = V3{0, 4, 0} + avant * 0.1f;
                    coller(i.point, i.normale);
                    choc_ = 0;
                    return;
                }
            }
            if (face > 0.2f) allure_ = std::min(allure_, std::max(1.f, SPRINT * (1.2f - face)));
        }
    } else pousse_ = 0;

    Impact i;
    const float genou = civil() ? 0.45f : 1;
    if (t.sol(pieds + V3{0, genou, 0}, genou + 0.65f, i) && i.normale.y > 0.5f) {
        const float e = i.point.y - pieds.y;
        pieds.y += e > 0 ? std::min(e, std::max(e * 14 * dt, 2 * dt)) : std::max(e, -9 * dt);   // marches et bordures adoucies
        if (pieds.y < i.point.y - 0.5f) pieds.y = i.point.y - 0.5f;
    } else {
        changer(AIR);
        tomber();
        vitesse = avant * allure_;
        sans_mur_ = 0.1f;
    }
}

void Joueur::en_l_air(const Terrain& t, V3 voulu, const Manette& m, float dt) {
    V3 plat = a_plat(vitesse);
    const float avant_plat = norme(plat);
    if (tire_ <= 0) plat = plat + voulu * (15 * dt);
    const float limite = std::max(avant_plat, 9.f), l = norme(plat);
    if (l > limite) plat = plat * (limite / l);
    vitesse = {plat.x, std::max(-CHUTE_MAX, vitesse.y - (tire_ > 0 ? 0.f : PESANTEUR) * dt), plat.z};
    pieds = pieds + vitesse * dt;
    haut = {0, 1, 0};
    if (norme(plat) > 1.5f) avant = tourner(avant, unite(plat), 1 - std::exp(-dt * 6));

    // Deux boules : les jambes et le buste.
    for (int k = 0; k < 2; k++) {
        const float y = k ? 1.35f : 0.45f, r = k ? 0.4f : 0.42f;
        V3 c = pieds + V3{0, y, 0}, n;
        if (!(t.collision.repousser(c, r, n) + t.mobiles.repousser(c, r, n))) continue;
        pieds = c - V3{0, y, 0};
        const float vn = scal(vitesse, n);
        if (n.y > 0.6f) continue;          // le sol est traité plus bas
        if (std::fabs(n.y) < 0.35f && sans_mur_ <= 0 && (vn < -0.5f || scal(voulu, n) < -0.3f)) {
            Impact i;
            // Bouton tenu : il s'accroche. Sinon il glisse, et Croix prend appui sur le mur pour en sauter.
            const bool appui = m.saut && !saut_tenu_;
            if ((m.esquive || appui) && permis.mur && t.collision.rayon(c, n * -1.f, 1.2f, i) && std::fabs(i.normale.y) < 0.35f) { coller(i.point, i.normale); return; }
        }
        if (vn < 0) vitesse = vitesse - n * vn;
    }
    Impact i;
    if (vitesse.y <= 0.5f && t.sol(pieds + V3{0, 0.9f, 0}, 0.9f + std::max(0.05f, -vitesse.y * dt), i) && i.normale.y > 0.5f) {
        pieds = i.point;
        choc_ = -vitesse.y;
        allure_ = std::min(SPRINT, norme(a_plat(vitesse)));
        if (allure_ > 0.5f) avant = unite(a_plat(vitesse));
        vient_d_atterrir_ = true;
        elance_ = false;
        changer(SOL);
    }
}

void Joueur::au_mur(const Terrain& t, const Manette& m, float cap, float dt) {
    if (!m.esquive) accroche_ = false;                    // le bouton relâché une fois, un nouvel appui lâche le mur
    if ((m.lacher || (m.esquive && !accroche_ && m.y < 0.3f)) && depuis > 0.15f) {
        sauter(haut * 2.5f);
        charge_haute_ = false;
        tomber();
        se_redresser();
        return;
    }
    // Le manche suit l'écran : vers le haut, on monte ; de côté, on longe le mur du côté montré par la caméra.
    V3 monte = sur_le_plan({0, 1, 0}, haut);
    if (norme(monte) < 0.3f) monte = sur_le_plan({std::sin(cap), 0, std::cos(cap)}, haut);
    monte = unite(monte);
    V3 cote = unite(vect(monte, haut) * -1.f);
    if (scal(cote, {std::cos(cap), 0, -std::sin(cap)}) < 0) cote = cote * -1.f;
    V3 d = monte * m.y + cote * m.x;
    const float force = std::min(1.f, norme(d)), but = force < 0.1f || charge > 0.2f ? 0 : (m.course ? std::max(GRIMPE_VITE, elan_mur_) : GRIMPE) * force;
    if (m.course && elan_mur_ > 0) { elan_mur_ -= permis.atouts.frein_mur * dt; if (elan_mur_ < GRIMPE_VITE) elan_mur_ = 0; }      // sprint au mur, acheté
    allure_ += borner(but - allure_, -25 * dt, 25 * dt);
    if (force > 0.1f) avant = tourner(avant, unite(d), 1 - std::exp(-dt * 10));
    avant = unite(sur_le_plan(avant, haut));
    vitesse = avant * allure_;
    const float pas = allure_ * dt;
    Impact i;
    const Collision& c = t.collision;
    // Angle rentrant : un autre mur, le sol ou un surplomb devant soi.
    if (pas > 0 && c.rayon(pieds + haut * 0.35f, avant, 0.45f + pas, i) && scal(i.normale, haut) < 0.75f) {
        if (i.normale.y > 0.6f) {
            const V3 n = unite(a_plat(haut));
            if (!place_debout(t, i.point + n * 0.45f)) { allure_ = 0; return; }
            pieds = i.point + n * 0.45f; haut = {0, 1, 0}; avant = n; allure_ = 1;
            changer(SOL);
            return;
        }
        if (i.normale.y > -0.5f) {
            const V3 n = i.normale, a = avant;
            pieds = i.point; haut = n;
            avant = norme(sur_le_plan(a, n)) > 0.2f ? unite(sur_le_plan(a, n)) : unite(sur_le_plan({0, 1, 0}, n));
            return;
        }
        allure_ = 0;
        return;
    }
    const V3 p = pieds + avant * pas;
    if (c.rayon(p + haut * 0.5f, haut * -1.f, 1.1f, i) && scal(i.normale, haut) > 0.5f) {
        pieds = i.point; haut = i.normale;
    } else if (c.rayon(p - haut * 0.35f + avant * 0.35f, avant * -1.f, 1.1f, i) && scal(i.normale, haut) < 0.6f) {
        // Arête : on passe de l'autre côté, ou sur le toit.
        const V3 ancien = haut;
        if (i.normale.y > 0.6f && !place_debout(t, i.point - ancien * 0.45f)) { allure_ = 0; return; }
        pieds = i.point - ancien * 0.05f; haut = i.normale;
        if (haut.y > 0.6f) {
            pieds = i.point - ancien * 0.45f;
            avant = unite(a_plat(ancien) * -1.f);
            haut = {0, 1, 0};
            allure_ = 2;
            changer(SOL);
            return;
        }
        avant = unite(sur_le_plan(ancien * -1.f, haut));
    } else if (allure_ > 0.5f && avant.y > 0.5f && !c.rayon(pieds + avant * 0.8f + haut * 0.4f, haut * -1.f, 1.2f, i)) {
        // Haut d'une grille ou d'un panneau sans épaisseur : on saute par-dessus.
        const V3 n = unite(a_plat(haut));
        pieds = pieds + avant * 0.5f;
        sauter(V3{0, 5.5f, 0} - n * 4.5f);
        haut = {0, 1, 0};
        avant = n * -1.f;
        sans_mur_ = 0.6f;
        return;
    } else {
        // Plus rien sous les mains : on ne quitte pas le mur sans l'avoir demandé.
        if (c.rayon(pieds + haut * 0.5f, haut * -1.f, 1.2f, i)) { pieds = i.point; haut = i.normale; allure_ = 0; }
        else { sauter(V3{0, 1, 0}); tomber(); se_redresser(); }
        return;
    }
    if (haut.y > 0.6f) {
        if (!place_debout(t, pieds)) { allure_ = 0; return; }
        haut = {0, 1, 0}; avant = unite(a_plat(avant));
        changer(SOL);
    }
}

// Cherche un mur où accrocher la toile : devant, en hauteur, de préférence sur un côté.
bool Joueur::accrocher(const Terrain& t, V3 voulu, float cap) {
    V3 f = a_plat(vitesse);
    if (norme(voulu) > 0.3f) f = unite(f * (1 / std::max(8.f, norme(f))) + unite(voulu) * 0.9f);
    else if (norme(f) > 4) f = unite(f);
    else f = {std::sin(cap), 0, std::cos(cap)};
    f = unite(f);
    const V3 lat{f.z, 0, -f.x}, o = pieds + V3{0, 1.6f, 0};
    float mieux = -1e9f;
    V3 choix;
    for (float az : {0.35f, -0.35f, 0.75f, -0.75f, 1.15f, -1.15f, 0.f})
        for (float el : {0.65f, 0.95f, 0.4f}) {
            V3 d = (f * std::cos(az) + lat * std::sin(az)) * std::cos(el) + V3{0, std::sin(el), 0};
            Impact i;
            if (!t.collision.rayon(o, d, 80, i) || i.point.y < o.y + 6 || i.distance < 8) continue;
            float s = -std::fabs(i.distance - 34) * 0.05f + std::cos(az) * 1.2f + (az * float(cote_) > 0 ? 0.5f : 0) - (az == 0 ? 2.5f : 0) +
                      std::min(1.f, (i.point.y - o.y) / 30);
            if (s > mieux) { mieux = s; choix = i.point; }
        }
    if (mieux < -1e8f) return false;
    cote_ = -cote_;
    attache = choix;
    // Le mur est sur le côté : tourner autour du vrai point d'accroche jetterait Spider-Man dessus.
    // Le mouvement se fait autour d'un point ramené au-dessus de la trajectoire.
    pivot = choix - lat * (scal(choix - o, lat) * 0.92f);
    const float d = norme(pivot - centre());
    cible_longueur_ = d * 0.88f;
    Impact i;                              // la toile raccourcit assez pour ne pas racler la rue
    if (t.sol(centre(), 200, i)) cible_longueur_ = std::min(cible_longueur_, std::max(6.f, pivot.y - i.point.y - 3.2f));
    return true;
}

void Joueur::au_fil(const Terrain& t, V3 voulu, const Manette& m, float dt) {
    V3 c = centre();
    if (!m.toile) {                        // on lâche : l'élan est gardé, avec un petit bonus en montant
        V3 v = vitesse;
        if (v.y > 0) v.y += 2.5f;
        sauter(v);
        elance_ = true;
        pieds = c - V3{0, BUSTE, 0};
        haut = {0, 1, 0};
        sans_fil_ = 0.12f;
        return;
    }
    vitesse.y -= PESANTEUR * dt;
    const V3 r = unite(c - pivot), sens = norme(vitesse) > 1 ? unite(vitesse) : V3{};
    vitesse = vitesse + sur_le_plan(voulu, r) * (8 * dt) + sur_le_plan(ecart_mur_, r) * dt + sens * ((m.course ? 11.f : 3.f) * permis.atouts.allure * permis.atouts.allure * dt * (c.y < pivot.y - longueur * 0.3f ? 1 : 0));
    const float l = norme(vitesse), limite = VITESSE_MAX * permis.atouts.allure;
    if (l > limite) vitesse = vitesse * (limite / l);
    c = c + vitesse * dt;
    longueur += borner(cible_longueur_ - longueur, -16 * dt, 0);
    V3 e = c - pivot;
    const float d = norme(e);
    if (d > longueur) {                    // toile tendue : la vitesse suit le cercle sans perdre de force
        e = e * (1 / d);
        const float radiale = scal(vitesse, e), avant_v = norme(vitesse);
        c = pivot + e * longueur;
        if (radiale > 0) {
            vitesse = vitesse - e * radiale;
            const float v = norme(vitesse);
            if (v > 0.5f) vitesse = vitesse * (std::min(avant_v, v * 1.02f) / v);
        }
    }
    haut = unite(tourner(haut, unite(pivot - c), 1 - std::exp(-dt * 7)));
    V3 a = a_plat(vitesse);
    if (norme(a) > 2) avant = tourner(avant, unite(a), 1 - std::exp(-dt * 5));
    V3 n;
    if (t.collision.repousser(c, 0.6f, n)) {
        const float vn = scal(vitesse, n);
        V3 tendu = c - pivot;                // un obstacle retient : la toile ne tire pas au travers
        longueur = std::max(longueur, norme(tendu));
        cible_longueur_ = std::max(cible_longueur_, longueur);
        Impact i;
        if (m.esquive && permis.mur && std::fabs(n.y) < 0.35f && vn < -0.3f * norme(vitesse) && t.collision.rayon(c, n * -1.f, 1.5f, i) && std::fabs(i.normale.y) < 0.35f) {
            coller(i.point, i.normale);
            sans_fil_ = 0.3f;
            return;
        }
        if (vn < 0) vitesse = vitesse - n * vn;
        if (n.y > 0.6f) {
            pieds = c - V3{0, 0.6f, 0};
            haut = {0, 1, 0};
            changer(AIR);
            tomber();
            sans_fil_ = 0.5f;
            return;
        }
    }
    pieds = c - haut * BUSTE;
    // En haut de l'arc la toile se détache ; si le bouton reste tenu, une autre part aussitôt.
    const V3 devant = a_plat(c - pivot);
    const bool monte = vitesse.y > 0 && scal(devant, a_plat(vitesse)) > 0 && c.y > pivot.y - longueur * 0.64f;    // 50 degrés
    const bool sommet = depuis > 0.5f && vitesse.y < 1.5f && c.y > pivot.y - longueur * 0.45f;
    if (depuis > 0.35f && ((charge <= 0 && (monte || sommet)) || c.y > pivot.y - 1.5f)) {
        V3 v = vitesse;
        if (v.y > 0) v.y += 1.5f;
        sauter(v);
        elance_ = true;
        pieds = c - V3{0, BUSTE, 0};
        haut = {0, 1, 0};
        sans_fil_ = 0.35f;
    }
}

// ------------------------------------------------------------------ choix des animations

void Joueur::animer(Animateur& a, float dt) {
    if (geste.a_jouer) {
        geste.a_jouer = false;
        a.jouer(geste.nom.c_str(), geste.boucle, 0.06f, geste.rythme);
        a.avancer(dt);
        return;
    }
    if (!geste_script.empty() && a.connait(geste_script.c_str())) {
        if (!a.joue(geste_script.c_str())) a.jouer(geste_script.c_str(), geste_boucle, 0.2f);
        a.avancer(dt);
        return;
    }
    switch (etat) {
    case SOL: {
        if (vient_d_atterrir_) {
            vient_d_atterrir_ = false;
            if (allure_ > 8.5f) a.jouer("SM2LND2SPRINT", false, 0.08f);
            else if (allure_ > 3) a.jouer("SM2LND2RUNHARD", false, 0.08f);
            else if (choc_ > 22) a.jouer("SM2JMPCHGLND", false, 0.06f);
            else a.jouer(choc_ > 11 ? "SMJMPTWOLND" : "SMJMPTWOLNDSOFT", false, 0.08f);
            break;
        }
        const bool atterrit = a.joue("SM2LND2SPRINT") || a.joue("SM2LND2RUNHARD") || a.joue("SM2JMPCHGLND") || a.joue("SMJMPTWOLND") || a.joue("SMJMPTWOLNDSOFT");
        const bool en_mouvement = a.joue("SM2LND2SPRINT") || a.joue("SM2LND2RUNHARD");
        if (charge > 0.18f && allure_ < 3) { a.jouer("SMIDL2JMPCHG2", false, 0.12f); break; }
        if (atterrit && !a.fini() && (en_mouvement ? allure_ > 2 : allure_ < 1)) break;
        const float f = atterrit ? 0.2f : 0.16f;
        if (civil()) { if (allure_ < 0.35f) a.jouer("SM2PPIDL", true, 0.25f); else a.jouer("SM2PPWALK", true, 0.2f, std::max(0.5f, allure_ / MARCHE)); break; }
        if (allure_ < 0.35f) {
            if (a.joue("SM2LISTEN1STRETCH") && !a.fini()) break;
            if (a.joue("SM2IDL") && depuis > 12 && std::fmod(depuis, 14.f) < dt) { a.jouer("SM2LISTEN1STRETCH", false, 0.35f); break; }
            a.jouer("SM2IDL", true, f + 0.06f);
        } else if (allure_ < 3.3f) a.jouer("SMWALK", true, f, std::max(0.5f, allure_ / MARCHE));
        else if (allure_ < 8.6f) a.jouer("SMRUN18", true, f, allure_ / COURSE);
        else a.jouer("SM2SPRINT", true, f, allure_ / SPRINT);
        break;
    }
    case AIR:
        if (!aerienne_) {                  // départ d'un saut ou d'un lâcher de toile
            if (elance_) {
                static const char* const FIGURES[4] = {"TESTSMSWGBRKA1", "TESTSMSWGBRKB1", "TESTSMSWGBRKC2", "TESTSMSWGBRKD"};
                a.jouer(FIGURES[figure_++ % 4], false, 0.12f);
                aerienne_ = "SMFALL";
            } else if (charge_haute_) { a.jouer("SM2JMPCHGFLY", false, 0.08f); aerienne_ = "SMFALL"; }
            else if (norme(a_plat(vitesse)) > 8.5f) { a.jouer("SMJMPSPRINTLNCH", false, 0.08f); aerienne_ = "SMJMPSPRINTFLY"; }
            else { a.jouer("SMJMPTWOLNCH", false, 0.06f); aerienne_ = "SMJMPTWOFLY"; }
            break;
        }
        if (vitesse.y < -27) { a.jouer("SMFFALL", true, 0.45f); break; }
        if (a.joue("SMFFALL") && vitesse.y < -20) break;
        if (tombe_ || a.fini() || a.joue("SMFFALL")) a.jouer(aerienne_, false, 0.25f);
        tombe_ = false;
        if (a.fini()) a.jouer("SMFALL", false, 0.3f);
        break;
    case MUR:
        if (depuis < dt * 1.5f && choc_ > 1) { a.jouer("SMFALL2WALL", false, 0.1f); break; }
        if (a.joue("SMFALL2WALL") && !a.fini() && allure_ < 0.5f) break;
        if (allure_ < 0.3f) a.jouer("SM2CRCHIDL", true, 0.2f);
        else if (allure_ < 4.2f) a.jouer("SMCRLLHNF1", true, 0.15f, std::max(0.4f, allure_ / GRIMPE), "SMCRLRHNF1");
        else if (allure_ > 8) a.jouer("SM2SPRINT", true, 0.15f, allure_ / SPRINT);
        else a.jouer("TESTSMCRAWLSPRINTL", true, 0.15f, allure_ / GRIMPE_VITE, "TESTSMCRAWLSPRINTR");
        break;
    case FIL:
        // Les huit poses SMSWGVERTxxx sont rangées par direction du mouvement : 0 = vers l'avant, 90 = vers le haut (hypothèse).
        a.balancer(std::atan2(vitesse.y, std::max(0.01f, norme(a_plat(vitesse)))), depuis < 0.1f ? 0.2f : 0.15f);
        break;
    case COMBAT: break;                    // le geste se joue jusqu'au bout
    }
    a.avancer(dt);
}

M4 Joueur::place(const Squelette& s, const std::vector<float>& trame) const {
    // La hauteur du bassin au-dessus du sol est dans la trame : c'est le seul canal « réel » du squelette.
    float sol = BUSTE;
    for (const Squelette::Groupe& g : s.groupes) if (g.codec == Squelette::REEL1 && g.nombre) sol = trame[size_t(g.decalage)];
    const V3 h = haut_vu_, a = unite(sur_le_plan(avant_vu_, h)), d = vect(h, a), p = pieds + h * sol;
    M4 m;
    const V3 L[4] = {d, h, a, p};
    for (int i = 0; i < 4; i++) { m.m[i][0] = L[i].x; m.m[i][1] = L[i].y; m.m[i][2] = L[i].z; }
    return m;
}

// ------------------------------------------------------------------ caméra

void Suivi::avancer(const Joueur& j, const Manette& m, const Terrain& t, float dt) {
    dt = std::min(dt, 0.1f);
    V3 vise = j.centre() + V3{0, j.etat == Joueur::MUR ? 0.f : 0.55f, 0};
    if (!pose_) { cible_ = vise; pose_ = true; }
    // La cible suit avec un léger retard, jamais plus de 1,5 m.
    cible_ = cible_ + (vise - cible_) * (1 - std::exp(-dt * 14));
    V3 e = cible_ - vise;
    if (norme(e) > 1.5f) cible_ = vise + unite(e) * 1.5f;

    if (std::fabs(m.vue_x) + std::fabs(m.vue_y) > 0.02f) libre_ = 1.2f; else libre_ = std::max(0.f, libre_ - dt);
    cap += m.vue_x * 2.8f * dt;
    pente = borner(pente + m.vue_y * 2 * dt, -1.35f, 1.2f);
    if (libre_ <= 0) {
        float but = cap, vite = 0, but_pente = pente, vite_pente = 0;
        const V3 plat = a_plat(j.vitesse);
        const float v = norme(plat);
        if (j.etat == Joueur::MUR) { but = std::atan2(-j.haut.x, -j.haut.z); vite = 2.2f; but_pente = 0.15f; vite_pente = 1.5f; }
        else if (v > 1) {
            but = std::atan2(plat.x, plat.z);
            vite = (j.etat == Joueur::FIL ? 1.3f : j.etat == Joueur::AIR ? 1.2f : 1.1f) * std::min(1.f, v / 8);
            but_pente = j.etat == Joueur::SOL ? -0.16f : borner(j.vitesse.y * 0.012f - 0.12f, -0.6f, 0.25f);
            vite_pente = 1.4f;
        }
        float ecart = std::remainder(but - cap, DEUX_PI);
        if (std::fabs(ecart) > 2.6f && j.etat == Joueur::SOL) ecart = 0;            // il vient vers nous : on ne pivote pas
        cap += ecart * (1 - std::exp(-dt * vite));
        pente += (but_pente - pente) * (1 - std::exp(-dt * vite_pente));
    }
    const float vit = norme(j.vitesse), voulue = j.etat == Joueur::SOL ? 4.2f : j.etat == Joueur::MUR ? 4.4f : 4.8f + std::min(1.6f, vit * 0.05f), portee = voulue * recul;
    champ += ((56 + std::min(11.f, std::max(0.f, vit - 10) * 0.45f)) - champ) * (1 - std::exp(-dt * 3));
    const V3 arriere{-std::sin(cap) * std::cos(pente), -std::sin(pente), -std::cos(cap) * std::cos(pente)};
    float libre = portee;
    Impact i;
    if (t.collision.rayon(cible_, arriere, portee + 0.35f, i)) libre = std::max(0.7f, i.distance - 0.35f);
    // On s'approche aussitôt d'un obstacle, on recule en douceur.
    distance_ = libre < distance_ ? libre : distance_ + (libre - distance_) * (1 - std::exp(-dt * 4));
    oeil = cible_ + arriere * distance_;
    if (t.sol(oeil + V3{0, 1.5f, 0}, 1.75f, i) && i.normale.y > 0.3f) oeil.y = std::max(oeil.y, i.point.y + 0.25f);
}

}  // namespace sm2

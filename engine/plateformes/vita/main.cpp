// Version PS Vita : Spider-Man dans la ville, ou visite libre à la caméra.
// Données : ux0:data/sm2vita/AMALGA.PAK, copié depuis son propre disque, et SONS.PAK (facultatif, tools/sons.py preparer).
#include "../../core/bruiteur.hpp"
#include "../../core/combat.hpp"
#include "../../core/costume.hpp"
#include "../commun/combat_rendu.hpp"
#include "../commun/jauges_rendu.hpp"
#include "../commun/gl.hpp"
#include "../commun/menus.hpp"
#include "../commun/monde_rendu.hpp"
#include "../commun/projection_rendu.hpp"
#include "../commun/rendu.hpp"
#include "../commun/texte.hpp"
#include "entrees.hpp"
#include "../../core/pave.hpp"
#include <psp2/touch.h>
#include "film.hpp"
#include <malloc.h>
#include <mutex>
#include <new>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <memory>

#ifndef DOSSIER
#define DOSSIER "ux0:data/sm2vita/"
#endif
#define VERSION_SM2 "01.02"
// Place perdue exprès : la fin du code tombait au ras du segment suivant, et vita-elf-create a besoin de quelques Ko entre les deux.
extern const volatile char marge_du_code[8192] = {1};

extern "C" { int _newlib_heap_size_user = 128 * 1024 * 1024; unsigned sceUserMainThreadStackSize = 1024 * 1024; }

#ifdef SM2_PILOTE
#include SM2_PILOTE
#endif
using namespace sm2;

namespace {

constexpr int L = 960, H = 544;
const float BLANC[4] = {1, 1, 1, 1}, JAUNE[4] = {1, 0.85f, 0.3f, 1}, OMBRE[4] = {0, 0, 0, 0.75f};

// Le journal. Ouvrir, écrire et fermer un fichier sur la carte mémoire arrête le programme de 130 à 200 ms (mesuré sur la console,
// 00.17) : dès que son fil tourne, les lignes attendent leur tour en mémoire et le jeu ne s'arrête plus.
struct Journal {
    std::mutex verrou;
    std::string attente;
    std::atomic<bool> ouvert{false}, fin{false};
    void vider() {
        std::string s;
        { std::lock_guard<std::mutex> g(verrou); s.swap(attente); }
        if (s.empty()) return;
        if (FILE* j = std::fopen(DOSSIER "journal.txt", "a")) { std::fwrite(s.data(), 1, s.size(), j); std::fclose(j); }
    }
} journal;

void noter(const char* f, ...) {
    char s[1024];
    va_list a;
    va_start(a, f);
    std::vsnprintf(s, sizeof s - 1, f, a);
    va_end(a);
    { std::lock_guard<std::mutex> g(journal.verrou); journal.attente += s; journal.attente += '\n'; }
    if (!journal.ouvert.load()) journal.vider();
}

int fil_journal(SceSize, void*) {
    while (!journal.fin.load()) { journal.vider(); sceKernelDelayThread(300000); }
    return sceKernelExitDeleteThread(0);
}

// Ce que le programme occupe dans sa réserve (_newlib_heap_size_user), et le plus haut atteint depuis le lancement.
// mallinfo parcourt tout le tas : un dixième de seconde à chaque fois. On compte donc nous-mêmes, au passage.
std::atomic<unsigned> tas_occupe{0};
unsigned octets_du_tas(bool plus_haut = false) {
    static unsigned haut = 0;
    const unsigned n = tas_occupe.load(std::memory_order_relaxed);
    if (n > haut) haut = n;
    return plus_haut ? haut : n;
}

void jalon(const char* quoi) { noter("    tas apres %s : %u Ko", quoi, octets_du_tas() / 1024); }

// Les gros blocs (sommets, collisions, paquets lus) ont leur propre réserve : mêlés aux petits, ils finissaient par ne plus trouver
// d'assez grand trou alors que 58 Mo étaient libres (arrêt de la 00.26).
constexpr size_t GROS = 32 * 1024;
constexpr unsigned RESERVE = 88 * 1024 * 1024, TAS_PLEIN = 216 * 1024 * 1024;
struct Reserve {
    char* debut = nullptr;
    SceClibMspace tas = nullptr;
    SceKernelLwMutexWork verrou;
    void ouvrir() {
        const SceUID bloc = sceKernelAllocMemBlock("gros blocs", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, RESERVE, nullptr);
        void* p = nullptr;
        if (bloc < 0 || sceKernelGetMemBlockBase(bloc, &p) < 0 || sceKernelCreateLwMutex(&verrou, "gros blocs", 0, 0, nullptr) < 0) return;
        if ((tas = sceClibMspaceCreate(p, RESERVE))) debut = static_cast<char*>(p);
    }
    bool a_moi(const void* p) const { return debut && p >= debut && p < debut + RESERVE; }
    void* prendre(size_t n) {
        if (!debut) return nullptr;
        sceKernelLockLwMutex(&verrou, 1, nullptr);
        void* p = sceClibMspaceMalloc(tas, SceSize(n));
        sceKernelUnlockLwMutex(&verrou, 1);
        return p;
    }
    void rendre(void* p) { sceKernelLockLwMutex(&verrou, 1, nullptr); sceClibMspaceFree(tas, p); sceKernelUnlockLwMutex(&verrou, 1); }
} reserve;

// Quand tout est pris : le chargement renonce et réessaiera (std::bad_alloc) ; les autres fils reçoivent le lest, et la ville s'allège.
char* lest = nullptr;
std::atomic<bool> a_court{false};
std::atomic<int> fil_qui_charge{-1};
void memoire_epuisee() {
    a_court = true;
    if (sceKernelGetThreadId() == fil_qui_charge.load()) throw std::bad_alloc();
    if (char* l = lest) { lest = nullptr; delete[] l; return; }
    if (FILE* j = std::fopen(DOSSIER "journal.txt", "a")) { std::fprintf(j, "MEMOIRE EPUISEE : %u Ko occupes\n", octets_du_tas() / 1024); std::fclose(j); }
    std::abort();
}

double secondes() { return double(sceKernelGetProcessTimeWide()) / 1e6; }

float manche(unsigned char v) {
    float x = (int(v) - 128) / 127.f;
    if (std::fabs(x) < 0.18f) return 0;
    x = (x - (x > 0 ? 0.18f : -0.18f)) / 0.82f;
    return x * std::fabs(x);                         // plus fin près du centre
}

struct Halte { std::atomic<bool> voulue{false}, la{false}; };          // le fil de chargement attend qu'on ait fini de tout remettre à neuf
struct Partage { Ville* ville; Atelier* atelier; Foule* foule; Monde* monde; Projection* projection; Costume* costume; Halte* halte; };

int fil_chargement(SceSize, void* arg) {
    Partage p = *static_cast<Partage*>(arg);
    fil_qui_charge = sceKernelGetThreadId();
    while (p.atelier->travailler(*p.ville)) {
        while (p.halte->voulue.load()) { p.halte->la = true; sceKernelDelayThread(1000); }
        p.halte->la = false;
        try {
        p.projection->etape(p.ville->archive);  // une scène de l'histoire
        p.costume->etape(p.ville->archive);     // Peter Parker
        p.monde->coulisses.etape(p.ville->archive);  // un délit ou un figurant demandé par un script
        p.foule->etape(p.ville->archive);  // un modèle de passant ou les voitures, entre deux quartiers
        } catch (const std::bad_alloc&) { sceKernelDelayThread(500000); }      // le temps que la ville s'allège
        sceKernelDelayThread(3000);
    }
    return sceKernelExitDeleteThread(0);
}

// Deux fils pour le son : l'un remplit les réserves depuis la carte mémoire, l'autre mélange et donne à la console.
struct PartageSon { Melangeur* m; std::atomic<bool>* fin; };

int fil_lecture(SceSize, void* arg) {
    PartageSon p = *static_cast<PartageSon*>(arg);
    while (!p.fin->load(std::memory_order_acquire)) if (!p.m->alimenter()) sceKernelDelayThread(10000);
    return sceKernelExitDeleteThread(0);
}

int fil_son(SceSize, void* arg) {
    PartageSon p = *static_cast<PartageSon*>(arg);
    constexpr int IMAGES = 512;                      // 11 ms ; la console garde un tampon pendant qu'on remplit l'autre
    const int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, IMAGES, Melangeur::TAUX, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) noter("sortie son refusee : 0x%08X", unsigned(port));
    else {
        static int16_t t[2][IMAGES * 2];
        for (int i = 0; !p.fin->load(std::memory_order_acquire); i ^= 1) {
            p.m->melanger(t[i], IMAGES);
            sceAudioOutOutput(port, t[i]);
        }
        sceAudioOutOutput(port, nullptr);
        sceAudioOutReleasePort(port);
    }
    return sceKernelExitDeleteThread(0);
}

// Un coup de main sur un autre cœur : on lui confie un travail, on fait autre chose, puis on l'attend.
class Aide {
public:
    void ouvrir();
    void lancer(std::function<void()> f) { if (fil_ < 0) { f(); return; } travail_ = std::move(f); en_cours_ = true; sceKernelSignalSema(debut_, 1); }
    void attendre() { if (en_cours_) { sceKernelWaitSema(fini_, 1, nullptr); en_cours_ = false; } }
    void fermer() { if (fil_ < 0) return; attendre(); travail_ = nullptr; sceKernelSignalSema(debut_, 1); sceKernelWaitThreadEnd(fil_, nullptr, nullptr); fil_ = -1; }
private:
    static int boucle(SceSize, void* arg) {
        Aide* a = *static_cast<Aide**>(arg);
        while (true) {
            sceKernelWaitSema(a->debut_, 1, nullptr);
            if (!a->travail_) break;
            a->travail_();
            sceKernelSignalSema(a->fini_, 1);
        }
        return sceKernelExitDeleteThread(0);
    }
    SceUID fil_ = -1, debut_ = -1, fini_ = -1;
    std::function<void()> travail_;
    bool en_cours_ = false;
};

SceUID lancer_fil(const char* nom, int (*f)(SceSize, void*), int priorite, unsigned pile, int coeur, SceSize n, void* arg) {
    SceUID id = sceKernelCreateThread(nom, f, 0x10000100 + priorite, pile, 0, coeur, nullptr);
    if (id < 0) noter("fil %s refuse : 0x%08X", nom, unsigned(id));
    else sceKernelStartThread(id, n, arg);
    return id;
}

void Aide::ouvrir() {
    debut_ = sceKernelCreateSema("aide debut", 0, 0, 1, nullptr);
    fini_ = sceKernelCreateSema("aide fini", 0, 0, 1, nullptr);
    if (debut_ < 0 || fini_ < 0) return;
    Aide* moi = this;
    fil_ = lancer_fil("aide", boucle, 0, 256 * 1024, SCE_KERNEL_CPU_MASK_USER_2, sizeof moi, &moi);
}

void ligne(Texte& t, float x, float y, float taille, const std::string& s, const float* c = BLANC) {
    t.ecrire(x + taille * 0.6f, y + taille * 0.6f, taille, s, OMBRE);
    t.ecrire(x, y, taille, s, c);
}

void ecran(Texte& t, const std::vector<std::string>& l) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    t.debut(L, H);
    float y = 200;
    for (const std::string& s : l) { ligne(t, 80, y, 3, s, y == 200 ? JAUNE : BLANC); y += 36; }
    t.fin();
    vglSwapBuffers(GL_FALSE);
}

// Points de départ du joueur. y = 0 : dans la rue ; sinon on part du premier toit trouvé dessous.
struct Lieu { const char* nom; float x, z, cap; };
const Lieu LIEUX[] = {
    {"AVENUE", 80, -144, 4.712f}, {"SOMMET", 38, 65, 1.2f}, {"EMPIRE STATE", 435.3f, 51.8f, 2.4f}, {"STATUE DE LA LIBERTE", 3775, -345, 0.15f}, {"THEATRE", -60, -200, 3.49f},
    {"CENTRAL PARK", -900, 0, 1.4f}, {"SUD DE MANHATTAN", 2350, 545, 0.4f},
};
constexpr int NB_LIEUX = int(sizeof LIEUX / sizeof *LIEUX);

void film(const char* nom) {
    FilmInfos i;
    const bool vu = jouer_film(DOSSIER "films/", nom, true, &i);
    noter("film %s : %s, %d images, %u Ko, code 0x%08X, %s", nom, vu ? "joue" : "non joue", i.images, i.memoire / 1024, unsigned(i.erreur), i.etape);
    noter("      %d morceaux dont %d empruntes, refus 0x%08X, premiere image en %.1f s", i.blocs, i.empruntes, unsigned(i.refus), i.attente);
}

unsigned taille_prise(void* p) { return reserve.a_moi(p) ? unsigned(sceClibMspaceMallocUsableSize(p)) : unsigned(malloc_usable_size(p)); }

void relester() {                          // sans passer par memoire_epuisee : s'il n'y a pas la place, tant pis
    void* p = reserve.prendre(3 * 1024 * 1024);
    if (!p && !(p = std::malloc(3 * 1024 * 1024))) return;
    tas_occupe.fetch_add(taille_prise(p), std::memory_order_relaxed);
    lest = static_cast<char*>(p);
}

}  // namespace

void* operator new(std::size_t n) {
    void* p;
    while (true) {
        if ((p = n >= GROS ? reserve.prendre(n) : nullptr) || (p = std::malloc(n ? n : 1)) || (p = reserve.prendre(n))) break;
        const std::new_handler h = std::get_new_handler();
        if (!h) std::abort();
        h();
    }
    tas_occupe.fetch_add(taille_prise(p), std::memory_order_relaxed);
    return p;
}
void operator delete(void* p) noexcept {
    if (!p) return;
    tas_occupe.fetch_sub(taille_prise(p), std::memory_order_relaxed);
    if (reserve.a_moi(p)) reserve.rendre(p); else std::free(p);
}
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

/* La langue des textes du jeu, choisie en préparant les fichiers du disque (« langue.txt », un mot en majuscules). */
static std::string lire_langue() {
    char mot[16] = "";
    if (FILE* f = std::fopen(DOSSIER "langue.txt", "r")) { if (std::fscanf(f, "%15[A-Z]", mot) != 1) mot[0] = 0; std::fclose(f); }
    return mot[0] ? mot : "FRENCH";
}

int main() {
    std::remove(DOSSIER "journal.txt");
    noter("SM2 Vita %s", VERSION_SM2);
    (void)marge_du_code[0];
    reserve.ouvrir();
    relester();
    noter("reserve des gros blocs : %s ; verrous entre les fils : %s", reserve.debut ? "prete" : "REFUSEE", __gthread_active_p() ? "actifs" : "ABSENTS");
    std::set_new_handler(memoire_epuisee);
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    vglUseTripleBuffering(GL_TRUE);        // 2 Mo de plus, et une image en retard ne fait plus sauter la suivante
    // Toute la mémoire d'un seul tenant (« phycont ») reste au système : le lecteur vidéo en a besoin pour ses images et son décodeur.
    vglInitWithCustomThreshold(0, L, H, 16 * 1024 * 1024, 0, 32 * 1024 * 1024, 0, SCE_GXM_MULTISAMPLE_2X);
    int cadence = 2;                                             // une image tous les deux balayages : 30 par seconde, régulières
    eglSwapInterval(0, cadence);
    noter("vitaGL pret : memoire video libre %u Ko, memoire libre %u Ko", unsigned(vglMemFree(VGL_MEM_VRAM) / 1024), unsigned(vglMemFree(VGL_MEM_RAM) / 1024));

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
    Rendu rendu;
    Texte texte;
    JaugesRendu jauges;
    rendu.preparer();
    texte.preparer();
    CarteRendu mini;
    Carte carte;
    mini.preparer();
    std::vector<ReperCarte> plan;
    ecran(texte, {"SM2 VITA " VERSION_SM2, "OUVERTURE DES DONNEES..."});

    auto ville = std::make_unique<Ville>();
    auto atelier = std::make_unique<Atelier>();
    auto visite = std::make_unique<Visite>();
    if (!ville->ouvrir(DOSSIER "AMALGA.PAK")) {
        noter("erreur : %s", ville->erreur().c_str());
        while (true) {
            ecran(texte, {"DONNEES INTROUVABLES", "COPIE AMALGA.PAK DE TON DISQUE DANS", "UX0:DATA/SM2VITA/", "", "START : QUITTER"});
            SceCtrlData m;
            sceCtrlPeekBufferPositive(0, &m, 1);
            if (m.buttons & SCE_CTRL_START) { sceKernelExitProcess(0); return 0; }
        }
    }
    film("activision");
    film("treyarch");
    jalon("l'ouverture");
    Texte titres;
    titres.preparer();
    police_des_titres(ville->archive, titres);
    noter("police du jeu : %s", police_du_jeu(ville->archive, texte, mini) ? "prete" : "INDISPONIBLE");
    double t = secondes();
    ecran(texte, {"SM2 VITA " VERSION_SM2, "REPERAGE DES QUARTIERS (PREMIER LANCEMENT)..."});
    std::vector<Emprise> emprises = lire_emprises(*ville, DOSSIER "quartiers.txt");
    visite->salles = lire_salles(*ville, DOSSIER "salles.txt");
    noter("%u quartiers et %u interieurs reperes en %.2f s", unsigned(emprises.size()), unsigned(visite->salles.size()), secondes() - t);
    t = secondes();
    auto terrain = std::make_unique<Terrain>();
    auto ciel = std::make_unique<Ciel>();
    if (ciel->charger(*ville)) { ville->lumiere = ciel->lumiere; rendu.ciel(*ciel); }
    else { ciel.reset(); noter("ciel illisible"); }
    noter("ciel en %.2f s", secondes() - t);
    t = secondes();
    {
        Quartier horizon;
        if (ville->charger_horizon(horizon)) { rendu.ajouter(horizon); terrain->poser(horizon); }
    }
    noter("horizon en %.2f s", secondes() - t);
    jalon("l'horizon");

    // Le héros : sans lui, il reste la visite libre.
    t = secondes();
    ecran(texte, {"SM2 VITA " VERSION_SM2, "PREPARATION DE SPIDER-MAN..."});
    auto heros = std::make_unique<Personnage>();
    const bool heros_pret = heros->charger(ville->archive, "SPIDERMAN", "SPIDERMAN", "spiderman");
    const int anims = heros_pret ? heros->prendre_animations(ville->archive, "CITY", animations_du_joueur()) : 0;
    noter("heros : %s, %d animations sur %u, %u triangles, en %.2f s", heros_pret ? "pret" : "ILLISIBLE", anims, unsigned(animations_du_joueur().size()),
          unsigned(heros->triangles()), secondes() - t);
    auto combat = std::make_unique<Combat>();
    t = secondes();
    const bool combat_pret = heros_pret && combat->preparer(ville->archive, *heros);
    combat->rencontres = combat_pret;
    noter("combat : %s, en %.2f s", combat_pret ? "pret" : "INDISPONIBLE", secondes() - t);
    jalon("le combat");
    // Les scripts du jeu : jetons, marqueurs d'astuce, points. La partie est gardée à côté des données.
    t = secondes();
    auto monde = std::make_unique<Monde>();
    monde->dialogues = true;
    auto costume = std::make_unique<Costume>();
    const std::string langue = lire_langue();
    const bool scripts = heros_pret && monde->preparer(ville->archive, langue);
    monde->lumiere = ville->lumiere;
    visite->voulues = &monde->salles_voulues;
    auto brancher = [&] {
        monde->terrain = terrain.get();
        monde->combat = combat.get();
        monde->delits_actifs = combat_pret;
        monde->joue_scenes = true;
        monde->joue_films = true;
        monde->commencer_histoire(ville->archive);
        monde->histoire_active = scripts;
    };
    auto projection = std::make_unique<Projection>();
    double attente_scene = 0;
    double attendre_memoire = 0;
    bool camera_fixe = false;                                 // la chute dans l'eau se regarde d'où l'on était
    bool commencee = false, heure_libre = true;                  // `heure_libre` : le ciel suit l'heure du jeu
    const int os_mains[2] = {heros->squelette.trouver("bip01 l hand"), heros->squelette.trouver("bip01 r hand")};
    auto menus = std::make_unique<Menus>(DOSSIER);
    if (!jauges.preparer(ville->archive)) noter("affichage du jeu incomplet : jauges de secours");
    if (const auto commun = ville->archive.partage("CITY"))              // les images des toiles et des coups
        for (int k = 0; k < Rendu::E_NB; k++) {
            const Ressource* r = commun->trouver(Rendu::noms_des_effets()[k], R_TEXTURE);
            Image im;
            if (r && lire_texture(commun->vue(*r), im) == Lecture::OK) rendu.image_effet(k, im);
        }
    if (!menus->preparer(DOSSIER "AMALGA.PAK", ville->archive, scripts ? monde.get() : nullptr, emprises)) noter("menus : images ou panneaux du jeu incomplets");
    noter("scripts : %s, en %.2f s ; derniere partie : %d", scripts ? "prets" : "INDISPONIBLES", secondes() - t, menus->parties.derniere());
    jalon("les scripts");
    brancher();
    jalon("l'histoire");
    double garde = 0;                                            // dernière écriture de la partie
    Animateur animateur;
    if (heros_pret) animateur.preparer(*heros);
    Joueur joueur;
    Suivi suivi;

    auto foule = std::make_unique<Foule>();
    monde->foule = foule.get();
    foule->lumiere = ville->lumiere;
    Halte halte;
    Partage partage{ville.get(), atelier.get(), foule.get(), monde.get(), projection.get(), costume.get(), &halte};
    int coups_vus = 0, victoires = 0;
    const SceUID fil = lancer_fil("chargement", fil_chargement, 20, 1024 * 1024, SCE_KERNEL_CPU_MASK_USER_1, sizeof partage, &partage);

    // Le son : facultatif, le jeu tourne sans.
    t = secondes();
    auto sons = std::make_unique<PaquetSons>();
    auto melangeur = std::make_unique<Melangeur>(*sons);
    auto bruiteur = std::make_unique<Bruiteur>(*sons, *melangeur);
    std::atomic<bool> fin_son{false};
    PartageSon partage_son{melangeur.get(), &fin_son};
    SceUID fils_son[2] = {-1, -1};
    const bool sonore = heros_pret && sons->ouvrir(DOSSIER "SONS.PAK");
    if (sonore) {
        const size_t gardes = bruiteur->preparer(*heros);
        fils_son[0] = lancer_fil("lecture son", fil_lecture, 10, 64 * 1024, SCE_KERNEL_CPU_MASK_USER_1, sizeof partage_son, &partage_son);
        if (scripts) monde->bruiteur = bruiteur.get();
        fils_son[1] = lancer_fil("son", fil_son, -20, 64 * 1024, SCE_KERNEL_CPU_MASK_USER_2, sizeof partage_son, &partage_son);
        noter("son : %u sons, %u Ko gardes, en %.2f s", unsigned(sons->nombre()), unsigned(gardes / 1024), secondes() - t);
    jalon("le son");
    } else noter("son : pas de SONS.PAK, le jeu sera muet");

    const SceUID fil_du_journal = lancer_fil("journal", fil_journal, 31, 64 * 1024, SCE_KERNEL_CPU_MASK_USER_1, 0, nullptr);
    journal.ouvert = fil_du_journal >= 0;

    foule->cachee = [&rendu](const Boite& b) { return rendu.cachee(b); };       // d'après l'image d'avant
    combat->cachee = foule->cachee;
    Aide aide;
    aide.ouvrir();

    unsigned avant = 0, retenus = 0;
    bool jeu = heros_pret, infos = menus->reglages().aide, ouvert = true, menu = false, pose = false, carre_pris = false;
    int lieu = 0, demo = 0, moment_voulu = 0;
    bool deplace_en_scene = false;
    float scene_prete = 1, ferme_depuis = 0, rouvre = 0;
    std::vector<Bloc> rames;                          // les voitures du métro, relevées avant que l'autre cœur ne parte
    constexpr float AVANCE_SCENE = 14;                               // secondes de ville prêtes avant de commencer une scène
    int suivi_avant = -1;
    Pave pave;
    double compte_a = 0, libre_compte = 0, pris_compte = 0;
    float heure_peinte = Ciel::reglages()[0].heure, heure_vue = heure_peinte, heure_voulue = heure_peinte;
    V3 arrivee;
    bool exacte = false;                                         // arrivée demandée par l'histoire, à une hauteur précise
    double detail[4] = {}, au_debut[4] = {};
    size_t a_peindre = 0;
    double peinture = 0, parts[6] = {};                  // pour le journal : héros, caméra, gestes, combat, ville, monde
    double precedent = secondes(), chrono = precedent, demande = 0, preparation = 0, envoi = 0, dessin = 0, calcul = 0, rue = 0, duree_scripts = 0, pire = 0, pire_envoi = 0, debut_lieu = precedent;
    int images = 0, charges = 0, lent = 0, aise = 0;
    float trop = 1e9f;                                           // distance d'affichage qui a déjà ramé
    float ips = 0;
    char s[128];
    auto aller = [&](int k) {
        lieu = k;
        exacte = false;
        joueur.placer({LIEUX[k].x, 0, LIEUX[k].z}, LIEUX[k].cap);
        suivi.placer(LIEUX[k].cap);
        combat->oublier();
        pose = false;                      // on attend que le sol soit chargé
        debut_lieu = secondes();
    };
    aller(0);
    auto ici = [&] {                       // ce qu'une partie retient en plus des variables du jeu
        EntetePartie e;
        e.pose = jeu && pose; e.ou = joueur.pieds; e.cap = suivi.cap;
        if (ciel) e.heure = Ciel::reglages()[size_t(moment_voulu)].heure;
        return e;
    };
    // Une autre partie que celle en cours : rien ne doit rester de l'ancienne, ni mission, ni script, ni objet. Le monde renaît à la même adresse.
    bool entame = false;
    auto tout_neuf = [&] {
        if (!scripts || !entame) return;
        entame = false;
        const double d = secondes();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        menus->attendre(0, L, H);
        vglSwapBuffers(GL_FALSE);
        halte.voulue = true;
        while (!halte.la.load()) sceKernelDelayThread(1000);
        aide.attendre();
        rendu.verser(size_t(-1));
        atelier->q = Quartier();
        atelier->etat.store(Atelier::LIBRE, std::memory_order_release);
        projection->oublier();
        ranger_scene(rendu);
        if (sonore) { bruiteur->taire(); monde->bruiteur = nullptr; }
        for (auto q = visite->presents.begin(); q != visite->presents.end();) {
            if (q->first == "HORIZON") { ++q; continue; }
            rendu.retirer(q->first); terrain->retirer(q->first);
            q = visite->presents.erase(q);
        }
        visite->trajet.clear(); visite->a_refaire.clear();
        for (const char* n : {"ENTITE", "ACTEUR", "AUTO", "DECOR", "ADVERSAIRE"}) rendu.oublier_tout(n);
        rendu.vider_textures_inutiles();
        combat->oublier();
        combat->heros = 0; combat->reflexes = false; combat->scripte = false; combat->sorte = -1;
        monde->~Monde();
        new (monde.get()) Monde();
        monde->preparer(ville->archive, langue);
        monde->lumiere = ciel ? ciel->lumiere : ville->lumiere;
        monde->foule = foule.get();
        if (sonore) monde->bruiteur = bruiteur.get();
        brancher();
        victoires = combat->victoires;
        commencee = false; deplace_en_scene = false;
        halte.voulue = false;
        while (halte.la.load()) sceKernelDelayThread(1000);
        noter("partie remise a neuf en %.2f s", secondes() - d);
    };
#ifdef SM2_PILOTE
    double pilote_vu = 0, fou = 0;
    int pilote_n = 0;
#endif
#ifdef SM2_ESSAI                           // sur PC seulement : ESSAI="mission,x,y,z,cap", pour essayer un moment précis de l'histoire
    auto essayer = [&] {
        float n = 0, x = 0, y = 0, z = 0, vers = 0, liste = -1;
        static bool fait = false;
        if (fait || !std::getenv("ESSAI") || std::sscanf(std::getenv("ESSAI"), "%f,%f,%f,%f,%f,%f", &n, &x, &y, &z, &vers, &liste) < 5) return;
        fait = true;
        if (liste >= 0) std::memcpy(&monde->machine.partage(1)[0xD88], &liste, 4);
        std::memcpy(&monde->machine.partage(1)[0xD6C], &n, 4);
        arrivee = {x, y, z};
        exacte = true; pose = false;
        joueur.placer(arrivee, vers * 0.01745f); suivi.placer(vers * 0.01745f);
        debut_lieu = secondes();
    };
#endif
    auto regler = [&] {
        menus->appliquer(melangeur.get(), bruiteur.get());
        cadence = menus->reglages().cadence == 60 ? 1 : 2;
        eglSwapInterval(0, cadence);
        infos = menus->reglages().aide;
        projection->tenue = menus->reglages().costume;
        if (heros->vetir(menus->reglages().costume)) { rendu.oublier_tout("HEROS"); noter("costume : %d", menus->reglages().costume); }
    };
    auto changer_mode = [&](bool heros_joue) {
        if (jeu == (heros_joue && heros_pret)) return;
        jeu = !jeu;
        if (jeu) { joueur.placer({visite->oeil.x, visite->oeil.y, visite->oeil.z}, visite->cap); suivi.placer(visite->cap); pose = true; }
        else { visite->oeil = suivi.oeil; visite->cap = suivi.cap; visite->pente = suivi.pente; }
    };
    regler();
    menus->demarrer();
    while (ouvert) {
        SceCtrlData m;
        sceCtrlPeekBufferPositive(0, &m, 1);
        {                                                 // double appui derrière la console : les consignes à gauche, les images par seconde à droite
            SceTouchData t;
            std::memset(&t, 0, sizeof t);
            Pave::Doigt d[8];
            int n = 0;
            if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) > 0) for (unsigned k = 0; k < t.reportNum && n < 8; k++) d[n++] = {t.report[k].id, float(t.report[k].x) / 1919, float(t.report[k].y) / 1087};
            const int cote = pave.lire(d, n, secondes());
            if (cote >= 0 && !menu && monde->scene.empty()) { menus->basculer(cote ? &Reglages::mesures : &Reglages::aide); infos = menus->reglages().aide; }
        }
        const unsigned appuis = m.buttons & ~avant;
        if (!(m.buttons & SCE_CTRL_SQUARE)) carre_pris = false;
        avant = m.buttons;
        double maintenant = secondes(), dt = maintenant - precedent;
#ifdef SM2_PILOTE                          // SAUTE=n : passe chaque scène après n secondes
        if (static const char* saute = std::getenv("SAUTE"); saute) {
            extern unsigned pilote_touches;
            static double scene_t = 0;
            scene_t = monde->scene.empty() ? 0 : scene_t + dt;
            pilote_touches = scene_t > std::atof(saute) && int(scene_t * 4) % 4 == 0 ? unsigned(SCE_CTRL_START) : 0;
        }
        // FOU=n : au hasard des touches pendant n secondes après chaque scène.
        if (static const char* f = std::getenv("FOU"); f && pose) {
            extern unsigned pilote_touches;
            extern int pilote_x, pilote_y;
            static bool scene_avant = false;
            static double prochain = 0;
            const bool scene = !monde->scene.empty();
            if (scene_avant && !scene) fou = std::atof(f);
            scene_avant = scene;
            fou -= dt;
            if (fou <= 0 || scene) { pilote_x = pilote_y = -1; if (!scene) pilote_touches = 0; }
            else if (maintenant > prochain) {
                static const unsigned T[] = {SCE_CTRL_RTRIGGER, SCE_CTRL_CROSS, SCE_CTRL_SQUARE, SCE_CTRL_TRIANGLE, SCE_CTRL_CIRCLE, SCE_CTRL_LTRIGGER, SCE_CTRL_UP, SCE_CTRL_RTRIGGER};
                prochain = maintenant + 0.05 + 0.7 * (std::rand() % 100) / 100;
                pilote_touches = T[std::rand() % 8] | (std::rand() % 3 ? 0 : T[std::rand() % 8]);
                pilote_x = std::rand() % 256; pilote_y = std::rand() % 4 ? 0 : 255;
            }
        }
#endif
        precedent = maintenant;
        const double brut = dt, pas = std::max(1.0, std::floor(dt * 60 + 0.5)) / 60;
        if (std::fabs(dt - pas) < 0.004) dt = pas;                  // l'écran avance par balayages entiers : le jeu aussi
        const double comptes[4] = {calcul, duree_scripts, envoi, dessin};
        if (brut > pire) { pire = brut; for (int k = 0; k < 4; k++) detail[k] = std::max(0., comptes[k] - au_debut[k]); }      // où est passé le temps de l'image la plus longue
        std::copy(comptes, comptes + 4, au_debut);
        const bool projette = jeu && !monde->scene.empty();       // une scène se prépare ou se joue
        // Un message ou une question du jeu : le monde attend la réponse.
        const bool parle = jeu && pose && scripts && monde->dialogue.ouvert && monde->scene.empty() && !menus->ouvert();
        if (parle) {
            Monde::Dialogue& d = monde->dialogue;
            if (d.question && appuis & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_UP | SCE_CTRL_DOWN)) { d.choix = 1 - d.choix; if (sonore) bruiteur->bruit("FX_CURSOROVER", 0.7f); }
            if (appuis & (SCE_CTRL_CROSS | SCE_CTRL_START)) { monde->repondre(d.question ? d.choix : 0); if (sonore) bruiteur->bruit("FX_SELECT", 0.7f); }
#ifdef SM2_PILOTE
            else if (static int vu = 0; std::getenv("PILOTE") && ++vu % 40 == 0) { std::printf("PANNEAU %s | %s | %s\n", d.titre.c_str(), d.texte.c_str(), d.question ? "oui ou non" : "ok"); monde->repondre(d.question && ((d.texte.find("COURS RAPIDE") != std::string::npos && !std::getenv("LECON")) || d.texte.find("QUITTER") != std::string::npos)); }
#endif
            else if (appuis & SCE_CTRL_CIRCLE) { monde->repondre(d.question ? 1 : 0); if (sonore) bruiteur->bruit("FX_CLEAR", 0.7f); }
        } else if (menus->ouvert()) {
            switch (menus->avancer(entrees(m), float(dt), ici(), sonore ? bruiteur.get() : nullptr)) {
            case Demande::NOUVELLE: tout_neuf(); menus->neuve(); monde->poser_taches(); jeu = heros_pret; heure_libre = true; aller(0);
#ifdef SM2_ESSAI
                essayer();
#endif
                break;
            case Demande::CHARGER: {
                EntetePartie e;
                tout_neuf();
                if (!menus->charger(e)) break;
                jeu = heros_pret;
                aller(0);
                monde->poser_taches();
                heure_libre = true;
                if (e.pose) { arrivee = e.ou; exacte = true; joueur.placer(e.ou, e.cap); suivi.placer(e.cap); }
                if (ciel) for (size_t k = 0; k < Ciel::reglages().size(); k++) if (std::fabs(Ciel::reglages()[k].heure - e.heure) < 0.1f) moment_voulu = int(k);
                break;
            }
            case Demande::VISITE_LIBRE: changer_mode(!jeu); break;
            case Demande::LIEU:
                if (jeu) aller((lieu + 1) % NB_LIEUX);
                else { Commandes c; c.lieu_suivant = true; visite->avancer(c, 0); }
                break;
            case Demande::HEURE:
                if (ciel) { heure_libre = false; moment_voulu = (moment_voulu + 1) % int(Ciel::reglages().size()); menus->ecrans.infos.heure = Ciel::reglages()[size_t(moment_voulu)].nom; }
                break;
            case Demande::ABANDONNER: monde->abandonner(); break;
            case Demande::REESSAYER: monde->reessayer_mission(); break;
            case Demande::PASSER: monde->passer_mission(); if (sonore) bruiteur->taire(); break;
            case Demande::REGLAGES: regler(); break;
            case Demande::TITRE: if (jeu && pose) menus->garder(menus->courant, ici()); menus->titre(); break;
            case Demande::DEMO: film(demo++ % 2 ? "attract_2" : "attract_1"); break;
            case Demande::QUITTER: ouvert = false; break;
            default: break;
            }
        } else if (appuis & (SCE_CTRL_START | SCE_CTRL_DOWN) && !projette && (jeu || appuis & SCE_CTRL_START)) {      // bas : la liste des tâches, sans passer par la pause
            if (jeu && pose && scripts) monde->appuyer("START");                             // le jeu l'attend pour finir sa leçon
            menus->pause(ici(), jeu ? LIEUX[lieu].nom : visite->lieu, ciel ? Ciel::reglages()[size_t(moment_voulu)].nom : "JOUR", !jeu);
            if (!(appuis & SCE_CTRL_START)) menus->ecrans.liste();
            if (sonore) bruiteur->bruit("FX_PAUSE", 0.7f);
        } else if (appuis & SCE_CTRL_SELECT && !projette && jeu && pose) {              // comme dans le jeu : « le zoom de la carte »
            monde->appuyer("SELECT");
            mini.zoomer();
            if (sonore) bruiteur->bruit("FX_SELECT", 0.6f);
        } else if (jeu && scripts && monde->magasin.demande && !projette) menus->magasin();
        else if (jeu && pose && scripts && monde->bilan.pret && !projette && monde->scene.empty()) {
            monde->bilan.pret = false;
#ifdef SM2_PILOTE
            if (std::getenv("BILAN") || !std::getenv("PILOTE"))
#endif
            menus->bilan(monde->bilan.temps, monde->bilan.gain);
        }
        menu = menus->ouvert() || parle;
        if (menu) retenus = m.buttons; else retenus &= m.buttons;      // le bouton qui ferme un panneau ne fait pas sauter le héros
        if (!menu && jeu && pose) menus->temps += dt;

        double a = secondes();
        Camera cam;
        bool filme = false;                    // une caméra de script montre la scène
        if (jeu) {
            Manette p;
            if (!menu) {
                const unsigned libres = m.buttons & ~retenus;
                p.x = manche(m.lx); p.y = -manche(m.ly);
                p.vue_x = manche(m.rx) * (menus->reglages().inverser_cotes ? -1.f : 1.f); p.vue_y = manche(m.ry) * (menus->reglages().inverser_haut_bas ? 1.f : -1.f);
                p.saut = libres & SCE_CTRL_CROSS;
                p.lacher = libres & SCE_CTRL_TRIANGLE;        // ~web
                p.toile = libres & SCE_CTRL_RTRIGGER;
                p.course = libres & SCE_CTRL_LTRIGGER;
                p.frappe = libres & SCE_CTRL_SQUARE;
                p.esquive = libres & SCE_CTRL_CIRCLE;         // ~counter : esquive, contre, et se coller aux murs
                p.reflexes = libres & SCE_CTRL_UP;
            }
            if (!pose) {
                Impact i;
                if (exacte && terrain->sol(arrivee + V3{0, 1.5f, 0}, 6, i)) arrivee = i.point;
                bool charge = true;        // les quartiers sous nos pieds d'abord : l'horizon seul mentirait sur la hauteur
                for (const Salle& s : visite->salles) if (visite->besoin(s, Visite::SEUIL)) charge = charge && visite->presents.count(s.nom);
                for (const Emprise& e : emprises)
                    if (joueur.pieds.y > SOUS_LA_VILLE && joueur.pieds.x > e.x0 && joueur.pieds.x < e.x1 && joueur.pieds.z > e.z0 && joueur.pieds.z < e.z1) charge = charge && visite->presents.count(e.nom);
                if (joueur.pieds.y > SOUS_LA_VILLE && secondes() - debut_lieu < 12 && !visite->pret(emprises, joueur.pieds, 250)) charge = false;      // et les alentours, pour ne pas entrer dans une ville trouée
                if (charge && exacte) {
                    joueur.placer(arrivee + V3{0, 0.05f, 0}, suivi.cap);
                    suivi.placer(suivi.cap);
                    pose = true;
                    exacte = false;
                    monde->transport = false;
                } else if (charge && terrain->collision.rayon({joueur.pieds.x, 500, joueur.pieds.z}, {0, -1, 0}, 505, i)) {
                    joueur.placer(i.point + V3{0, 0.05f, 0}, LIEUX[lieu].cap);
                    suivi.placer(LIEUX[lieu].cap);
                    pose = true;
                    noter("%s : pret en %.2f s", LIEUX[lieu].nom, secondes() - debut_lieu);
                } else if (charge) {       // de l'eau ou un trou sous nous : le sol le plus proche, en spirale
                    for (int k = 1; k < 600 && !pose; k++) {
                        const float r = 4 * std::sqrt(float(k)), g = float(k) * 2.4f, x = joueur.pieds.x + r * std::cos(g), z = joueur.pieds.z + r * std::sin(g);
                        if (!terrain->collision.rayon({x, 500, z}, {0, -1, 0}, 505, i)) continue;
                        joueur.placer(i.point + V3{0, 0.05f, 0}, LIEUX[lieu].cap);
                        suivi.placer(LIEUX[lieu].cap);
                        pose = true;
                    }
                    noter("%s : pas de sol a l'arrivee, %s", LIEUX[lieu].nom, pose ? "pose a cote" : "lieu suivant");
                    if (!pose) aller((lieu + 1) % NB_LIEUX);
                }
            } else if (!menu) {
                const int avant_r = joueur.repeches;
                if (scripts) {
                    const double d = secondes();
                    monde->observer(joueur);
                    monde->sante = combat->sante;
                    if (images % 30 == 0) monde->delits(joueur.pieds, 170, combat->lieux);
                    if (combat->victoires != victoires) { victoires = combat->victoires; monde->recompenser(100); }
                    combat->rencontres = false;                      // les délits viennent des scripts du jeu
                    // Tant que la ville d'une scène se charge, l'histoire retient son souffle : ni titres, ni sons, ni soleil en avance sur l'image.
                    const bool scene_en_route = monde->scene.empty() || (commencee && projection->etat() == Projection::PRETE);
                    entame = true;
                    bool action = appuis & SCE_CTRL_SQUARE;
#ifdef SM2_PILOTE                          // sur PC seulement : le héros automatique du banc joue la mission
                    if (std::getenv("PILOTE") && (fou <= 0 || std::getenv("SEUL")) && monde->scene.empty() && maintenant - pilote_vu >= 1 / 30.) {
                        V3 q = joueur.pieds;
                        c_cap = suivi.cap;
                        pilote_heros = &joueur;
                        action = piloter(*monde, *combat, *terrain, q, float(pilote_n) / 30, pilote_n) || action;
                        pilote_n++; pilote_vu = maintenant;
                        if (scal(q - joueur.pieds, q - joueur.pieds) > 1e-6f) { joueur.pieds = q; joueur.vitesse = {}; }
                    }
#endif
                    if (scene_en_route && monde->avancer(joueur.pieds, action && monde->scene.empty(), float(dt))) carre_pris = true;
                    if (monde->scene.empty()) {
                        if (appuis & SCE_CTRL_CROSS) monde->appuyer("X");
                        if (appuis & SCE_CTRL_TRIANGLE) monde->appuyer("TRIANGLE");
                        if (appuis & SCE_CTRL_CIRCLE) monde->appuyer("CIRCLE");
                        if (appuis & SCE_CTRL_SELECT) monde->appuyer("SELECT");
                    }
                    if (monde->transport && pose && !monde->scene.empty()) {      // la caméra est ailleurs : ni attente, ni écran noir
                        arrivee = monde->transport_ou;
                        joueur.placer(arrivee, suivi.cap);
                        deplace_en_scene = true;
                        monde->transport = false;
                    } else if (monde->transport && pose) {            // l'histoire nous attend ailleurs
                        noter("transport : %.0f %.0f %.0f", monde->transport_ou.x, monde->transport_ou.y, monde->transport_ou.z);
                        arrivee = monde->transport_ou;
                        exacte = true;
                        pose = false;
                        joueur.placer(arrivee, suivi.cap);
                        combat->oublier();
                        debut_lieu = secondes();
                    }
                    if (!monde->scene.empty()) p = Manette();
                    duree_scripts += secondes() - d;
                    if (carre_pris) p.frappe = false;            // le marqueur a pris le bouton, jusqu'à ce qu'il remonte
                    if (monde->fige || (monde->bandeau.chapitre && joueur.etat == Joueur::SOL)) p = Manette();
                    joueur.facile = monde->balancement_facile = menus->reglages().balancement_facile;
                    joueur.permis = monde->permis();
                    monde->appliquer_murs(*terrain);
                    p = joueur.permise(p);
                    if (costume->vouloir(monde->costume)) { rendu.oublier_tout("HEROS"); noter("tenue : %s", monde->costume.empty() ? "spiderman" : monde->costume.c_str()); }
                    if (monde->a_garder && maintenant - garde > 5) {
                        if (!menus->garder(menus->courant, ici())) { noter("partie non gardee : %s", menus->parties.erreur().c_str()); monde->a_garder = false; }
                        garde = maintenant;
                    }
                }
                const double t0 = secondes();
                float cap_marche = suivi.cap;
                if (scripts) monde->mener_heros(joueur, p, cap_marche);
                monde->tenir(joueur, p, suivi.cap);
                if (float c = 0; scripts && monde->tenir_arcade(joueur, p, float(dt), c)) { suivi.placer(c); cap_marche = c; }
                const bool coule = scripts && (!pose || monde->couler(joueur, p, float(dt)));
                combat->avancer(joueur, p, *terrain, suivi.cap, float(dt));
                joueur.avancer(p, *terrain, cap_marche, float(dt) * monde->ralenti() * combat->rythme_heros());
                monde->accrocher(joueur);
                if (joueur.repeches != avant_r) suivi.placer(joueur.etat == Joueur::MUR ? std::atan2(-joueur.haut.x, -joueur.haut.z) : suivi.cap);
                gerbe(rendu, *monde);
                camera_fixe = coule;
                parts[0] += secondes() - t0;
            }
            if (const int coups = combat->coups_portes + combat->coups_recus; coups != coups_vus) {
                coups_vus = coups;
                foule->effrayer(joueur.pieds, 25, *terrain);
            }
            if (pose) {
                double t = secondes();
                auto part = [&](int k) { const double u = secondes(); parts[k] += u - t; t = u; };
                suivi.recul = monde->recul;
                if (!camera_fixe) suivi.avancer(joueur, p, *terrain, float(dt));
                part(1);
#ifdef SM2_PILOTE
                if (pilote_cam) { const V3 d = unite(pilote_q - pilote_o); suivi.oeil = pilote_o; suivi.cap = std::atan2(d.x, d.z); suivi.pente = std::asin(d.y); }
#endif
                if (V3 o, q; scripts && monde->camera_arcade(o, q)) { const V3 d = unite(q - o); suivi.oeil = o; suivi.cap = std::atan2(d.x, d.z); suivi.pente = std::asin(d.y); }
                // La rue vit sur un autre cœur pendant qu'on habille les personnages ; d'ici à `attendre`, ne pas toucher au terrain.
                rames.clear();
                if (scripts) monde->wagons(joueur.pieds, rames);
                if (!menu) aide.lancer([&, dt, lent = monde->lenteur(), vue = filme ? cam.oeil : suivi.oeil, cap = filme ? cam.cap : suivi.cap] { foule->avancer(joueur.pieds, vue, cap, *terrain, float(dt) * lent); monde->vehicules.publier(*terrain, foule.get()); terrain->mobiles.liste.insert(terrain->mobiles.liste.end(), rames.begin(), rames.end()); });
                if (costume->gestes_prets(*heros)) noter("gestes des scripts prets");
                if (!menu) { joueur.animer(animateur, float(dt)); monde->geste_joue(joueur, animateur.fini()); }
                if (!menu && sonore) bruiteur->avancer(joueur, animateur, suivi.oeil, suivi.cap, endroit(emprises, joueur.pieds), float(dt));
                if (!menu && sonore) bruiteur->combat(*combat, joueur);
                const M4 place = joueur.place(heros->squelette, animateur.trame());
                Personnage& tenue = costume->sur(*heros);
                tenue.habiller(animateur.trame().data(), place, monde->lumiere);
                Boite b;
                b.ajouter(joueur.pieds - V3{3, 3, 3});
                b.ajouter(joueur.pieds + V3{3, 3, 3});
                if (suivi.trop_pres()) { b = Boite(); b.ajouter({0, -90000, 0}); }
                rendu.mobile("HEROS", tenue.lots, tenue.images, b);
                monde->corps_heros.squelette = &heros->squelette; monde->corps_heros.os = &tenue.os; monde->corps_heros.place = place; monde->corps_heros.cache = suivi.trop_pres();
                for (int k = 0; k < 2; k++) if (os_mains[k] >= 0) {
                    const auto& o = tenue.os[size_t(os_mains[k])].m[3];
                    monde->mains[k] = place.point({o[0], o[1], o[2]});
                }
                part(2);
                combat->main_tire = monde->mains[1];
                combat->habiller(suivi.oeil, V3{std::sin(suivi.cap), 0, std::cos(suivi.cap)}, monde->lumiere, menu ? 0 : float(dt));
                montrer(rendu, *combat, joueur.pieds);
                part(3);
                const double w = secondes();
                aide.attendre();
                rue += secondes() - w;
                rendu.effets(joueur, costume->sur(*heros), place, *terrain);
            }
            cam.oeil = pose ? suivi.oeil : V3{joueur.pieds.x, 300, joueur.pieds.z};
            cam.cap = suivi.cap; cam.pente = suivi.pente; cam.champ = suivi.champ; cam.proche = joueur.pieds.y > SOUS_LA_VILLE ? 0.4f : 0.25f;      // en ville, un plan proche plus loin : moins de clignotements
            filme = false;
            if (V3 o, v; scripts && monde->camera_script(o, v)) {
                const V3 d = v - o;
                filme = true;                         // la foule de l'image suivante vit devant cette caméra-là
                cam.oeil = o; cam.cap = std::atan2(d.x, d.z); cam.pente = std::atan2(d.y, std::max(0.001f, std::hypot(d.x, d.z)));
                cam.champ = 58.7f;                    // 90° en largeur, mesurés sur la pizzeria ; le jeu y perd ses bords du haut et du bas : c'est la forme de notre écran
            }
            if (pose && monde->bandeau.chapitre && joueur.etat == Joueur::SOL) camera_de_chapitre(cam, joueur, *terrain, monde->bandeau.t);
            visite->oeil = joueur.pieds;
        } else {
            Commandes c;
            if (!menu) {
                c.avance = -manche(m.ly); c.cote = manche(m.lx);
                c.tourne = manche(m.rx); c.incline = -manche(m.ry);
                c.monte = (m.buttons & SCE_CTRL_RTRIGGER ? 1.f : 0.f) - (m.buttons & SCE_CTRL_LTRIGGER ? 1.f : 0.f);
                c.rapide = m.buttons & SCE_CTRL_CROSS;
            }
            visite->avancer(c, float(dt));
            cam.oeil = visite->oeil; cam.cap = visite->cap; cam.pente = visite->pente;
            rendu.oublier("HEROS");
            for (int k = 0; k < Combat::MONTRES; k++) rendu.oublier("ADVERSAIRE" + std::to_string(k));
        }
        bool en_scene = false;
        if (jeu && !monde->scene.empty()) {
            const int e = projection->etat();
            if (e == Projection::LIBRE) {
                projection->demander({monde->scene, monde->plans_scene, monde->distribution(), monde->paquet_mission(), monde->lumiere});
                commencee = false;
                attente_scene = maintenant;
            } else if (e == Projection::ECHEC) {
                noter("scene %s illisible", monde->scene.c_str());
                projection->arreter();
                monde->scene.clear();
            } else if (e == Projection::PRETE && !commencee) {      // la ville autour de la caméra d'abord
                visite->oeil = projection->depart();
                if (visite->trajet.empty() && visite->oeil.y > SOUS_LA_VILLE) visite->suivre(emprises, projection->trajet(), Projection::PAS_TRAJET);
                scene_prete = visite->avance(AVANCE_SCENE);
                bool la = maintenant - attente_scene > 0.3;
                for (const Salle& s : visite->salles) if (visite->besoin(s, Visite::SEUIL) && !visite->presents.count(s.nom)) la = false;
                if (scene_prete < 1 || rendu.en_cours()) la = false;
                if (la || maintenant - attente_scene > 45) {
                    commencee = true;
                    if (sonore) bruiteur->parler(majuscules(projection->nom().substr(projection->nom().find_last_of("\\/") + 1)));
                    noter("scene %s : %.1f s, prete en %.1f s, %u quartiers sur %u du trajet", projection->nom().c_str(), projection->duree(), maintenant - attente_scene, unsigned(visite->presents.size()), unsigned(visite->trajet.size()));
                }
            } else if (e == Projection::PRETE) {
                const bool passer = appuis & (SCE_CTRL_CROSS | SCE_CTRL_START) && projection->temps() > 1;
                if (passer || !projection->avancer(float(dt), monde->lumiere)) {
                    std::vector<Monde::Tenu> tenus;
                    noter("scene %s a %.1f s", passer ? "passee" : "jouee", projection->temps());
                    for (const Projection::Place& q : projection->places()) tenus.push_back({q.nom, q.pieds, q.avant});
                    monde->ranger_roles(tenus);
                    projection->arreter();
                    if (sonore) bruiteur->taire();
                    ranger_scene(rendu);
                    monde->scene.clear();
                    visite->oeil = joueur.pieds;
                } else {
                    en_scene = true;
                    if (monde->roles_en_scene.empty()) for (const Scene::Role& q : projection->roles()) monde->roles_en_scene.insert(majuscules(q.nom));
                    cam = camera_de(*projection, float(L) / float(H));
                    visite->horloge = projection->temps();
                    visite->oeil = cam.oeil;
                    montrer(rendu, *projection);
                    rendu.oublier("HEROS");
                }
            }
        }
        if (monde->scene.empty()) {
            visite->trajet.clear();
            if (monde->heros_place) {                   // il reste où la scène l'a laissé, sauf si l'histoire l'emmène ailleurs
                monde->heros_place = false;
                if (!deplace_en_scene && pose) { const float vers = std::atan2(monde->heros_avant.x, monde->heros_avant.z); joueur.placer(monde->heros_pieds + V3{0, 0.05f, 0}, vers); suivi.placer(vers); }
            }
            if (deplace_en_scene) {                     // l'histoire l'a emmené pendant la scène : on le pose maintenant
                deplace_en_scene = false;
                exacte = true;
                pose = false;
                joueur.placer(arrivee, suivi.cap);
                debut_lieu = secondes();
            }
        }
        if (!monde->film.empty()) {
            const std::string nom = monde->film.substr(monde->film.find_last_of("\\/") + 1);
            bruiteur->pause(true);
            film(nom.c_str());
            bruiteur->pause(false);
            monde->film.clear();
            precedent = secondes();
        }
        const bool noir = jeu && !monde->scene.empty() && !en_scene;
        // Le tri de ce qui se voit se fait sur l'autre cœur, pendant que celui-ci prépare les personnages.
        const bool d_avance = jeu && pose && !menu && !noir;
        cam.loin = visite->visible_a * 1.2f;
        if (d_avance) aide.lancer([&, cam] { rendu.prevoir(cam, L, H); });
        const double t_ville = secondes();
        // L'heure du jeu, ou celle choisie dans le menu. La ville se repeint au fil des images : ni saut, ni relecture de la carte mémoire.
        if (ciel) {
            const float voulue = heure_libre && monde->histoire_active ? monde->heure / 3600 : Ciel::reglages()[size_t(moment_voulu)].heure;
            const bool file = jeu && monde->jour_file(), cache = menu || noir || (jeu && !pose);
            // L'heure change d'un coup sous nos yeux (un script, une mission) : le ciel y glisse à l'allure où
            // le jeu presse lui-même la journée (960 fois le temps réel, soit 16 minutes par seconde).
            const float saut = std::remainder(voulue - heure_vue, 24.f), glisse = float(dt) * 0.27f;
            const bool glissade = !cache && !file && std::fabs(saut) > 0.3f;
            heure_vue = glissade ? heure_vue + std::max(-glisse, std::min(glisse, saut)) : voulue;
            heure_vue -= 24 * std::floor(heure_vue / 24);
            const bool presse = glissade || std::fabs(std::remainder(voulue - heure_voulue, 24.f)) > 0.05f * float(dt);
            heure_voulue = voulue;
            const float ecart = std::fabs(std::remainder(heure_vue - heure_peinte, 24.f));
            // Des pas égaux à l'œil : serrés à l'aube et au crépuscule, rares en plein jour.
            if ((file ? ecart > 0.04f : ecart > 0.25f || ciel->ecart(heure_vue) > 0.025f) && (!rendu.a_repeindre() || ecart > 1)) {
                heure_peinte = heure_vue;
                ciel->regler(heure_vue);
                foule->lumiere = ciel->lumiere;
                monde->changer_lumiere(ciel->lumiere);
                rendu.ciel(*ciel);
                rendu.eclairer(ciel->lumiere, ecart > 1 || cache);
            }
            if (cache || file) { if (rendu.a_repeindre() || !file) rendu.repeindre(cache ? 120000 : 100000); a_peindre = 0; }
            else a_peindre = presse ? 24000 : 12000;                   // plus bas, sur l'autre cœur, pendant que celui-ci dessine
        }
        const double t_monde = secondes();
        parts[4] += t_monde - t_ville;
        if (!menu && !jeu) foule->avancer(cam.oeil, cam.oeil, cam.cap, *terrain, float(dt));
        rendu.foule(*foule);
        if (scripts) { monde->scene_a_l_image = en_scene; montrer(rendu, *monde, cam); }
        parts[5] += secondes() - t_monde;
        if (d_avance) aide.attendre();
        calcul += secondes() - a;

        // Le fil de la partie, dans le journal : de quoi savoir ce qui se passait avant un incident.
        const int suivi_ = (menu ? 1 : 0) | (monde->en_mission() ? 2 : 0) | (monde->mission_attendue() ? 4 : 0) | (monde->delit_en_cours() ? 8 : 0) | (monde->defi_en_cours() ? 16 : 0) | (en_scene ? 32 : 0) | monde->prochaine_mission() << 8;
        if (scripts && suivi_ != suivi_avant) {
            suivi_avant = suivi_;
            noter("  %.1f s : mission %d%s%s%s%s%s%s, tas %u Ko", maintenant, monde->prochaine_mission(), monde->en_mission() ? " en cours" : monde->mission_attendue() ? " demandee" : "", menu ? ", menu" : "",
                  en_scene ? ", scene " : "", en_scene ? monde->scene.c_str() : "", monde->delit_en_cours() ? ", delit" : "", monde->defi_en_cours() ? ", defi" : "", octets_du_tas() / 1024);
        }

        // Ce qu'on regarde passe d'abord ; ce que la caméra d'une scène va montrer, d'avance.
        visite->ancre = joueur.pieds;
        visite->regard = cam.avant();

        // Échanges avec le fil de chargement : au plus un quartier par image.
        int etat = atelier->etat.load(std::memory_order_acquire);
        if (rendu.en_cours()) {            // l'envoi se fait par petits morceaux, sauf pendant une attente
            a = secondes();
            rendu.verser(jeu && pose && !menu && !noir ? 400 * 1024 : size_t(-1));
            const double cout = secondes() - a;
            envoi += cout;
            pire_envoi = std::max(pire_envoi, cout);
        }
        if ((etat == Atelier::PRET || etat == Atelier::ECHEC) && !rendu.en_cours()) {
            a = secondes();
            preparation += a - demande;
            if (etat == Atelier::PRET) {
                terrain->poser(atelier->q);
                if (scripts) monde->poser(atelier->q);
                carte.poser(atelier->q.plan);
                rendu.commencer(std::move(atelier->q));
            } else noter(atelier->a_court ? "memoire a court : %s attendra" : "quartier illisible : %s", atelier->nom.c_str());
            if (atelier->a_court.exchange(false)) attendre_memoire = secondes() + 1.5;
            else {
                if (atelier->nom != "HORIZON") visite->presents[atelier->nom] = atelier->detail;
                visite->a_refaire.erase(atelier->nom);
            }
            atelier->q = Quartier();
            envoi += secondes() - a;
            pire_envoi = std::max(pire_envoi, secondes() - a);
            charges++;
            atelier->etat.store(Atelier::LIBRE, std::memory_order_release);
        } else if (etat == Atelier::LIBRE) {
            for (const std::string& q : visite->a_retirer(emprises)) { rendu.retirer(q); terrain->retirer(q); monde->retirer(q); visite->presents.erase(q); }
            rendu.vider_textures_inutiles();
            if (a_court.exchange(false)) {               // tout de suite, sans attendre le relevé
                visite->visible_a = std::max(450.f, visite->visible_a * 0.75f);
                visite->detail_a = std::max(60.f, visite->detail_a * 0.67f);
                noter("memoire a court : tas %u Ko, horizon a %.0f m, details a %.0f m", octets_du_tas() / 1024, visite->visible_a, visite->detail_a);
            } else if (!lest && octets_du_tas() < TAS_PLEIN / 100 * 80) relester();
            if (secondes() >= attendre_memoire && visite->prochain(emprises, atelier->nom, atelier->detail)) {
                if (ciel) ville->lumiere = ciel->lumiere;
                ville->presentes = rendu.textures_presentes();
                demande = secondes();
                atelier->etat.store(Atelier::DEMANDE, std::memory_order_release);
            }
        }

        a = secondes();
        cam.loin = visite->visible_a * 1.2f;
        rendu.temps += float(dt);
        const bool ferme = (noir || (jeu && !pose)) && !menu;                        // écran noir tant que la ville n'est pas là
        const bool peint = a_peindre && rendu.prevoir_peinture(a_peindre);
        if (peint) aide.lancer([&] { rendu.calculer_peinture(); });
        a_peindre = 0;
        if (menus->plein() || ferme) glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);     // le menu cache tout : la ville n'est pas dessinee
        else rendu.image(cam, L, H);
        if (scripts && jeu && !en_scene && !menu) for (int k = 0; k < 2; k++) if (const float v = k ? monde->ecran_blanc() : monde->ecran_noir(); v > 0) {      // l'explosion de Shocker
            const float c[4] = {k ? 1.f : 0.f, k ? 1.f : 0.f, k ? 1.f : 0.f, std::min(1.f, v)};
            texte.debut(L, H);
            texte.panneau(0, 0, float(L), float(H), c);
            texte.fin();
        }
        const bool aux_commandes = jeu && pose && !menu && !en_scene && !noir && monde->affichage();
        if (aux_commandes && jauges.pret()) { jauges.observer(*monde, *combat, joueur, float(dt)); jauges.reperer(*monde, *combat, cam, terrain->collision, L, H); jauges.dessiner(L, H); }
        if (aux_commandes && !monde->bandeau.chapitre && !monde->sans_jauges()) {
            if (images % 6 == 0) reperes(*monde, *combat, mini.portee, plan, mini.taille > 1.2f);
            mini.avancer(float(dt));
            mini.dedans = terrain->dans_une_salle(joueur.pieds);
            mini.dessiner(carte, joueur.pieds, std::atan2(joueur.avant.x, joueur.avant.z), suivi.cap, plan, L, H);
        }
        if (aux_commandes && !monde->bandeau.chapitre && jauges.pret() && monde->gain_reste > 0) { titres.debut(L, H); points_du_heros(titres, *monde, H); titres.fin(); }
        if (aux_commandes && !monde->bandeau.chapitre && jauges.pret()) { titres.debut(L, H); cadres_verts(titres, *monde, jauges.etat, L, H); titres.fin(); }
        if (aux_commandes && monde->bandeau.chapitre) { titres.debut(L, H); titre_de_chapitre(titres, *monde, L, H); titres.fin(); }
        // Une attente courte reste noire ; une longue montre l'écran de chargement du jeu.
        bruiteur->sourdine(scripts && jeu && !menu && !en_scene && monde->voile > 0.97f);
        bruiteur->pause(menu || ferme);                                              // ni ambiance ni voix sur un écran de chargement
        ferme_depuis = ferme ? ferme_depuis + float(dt) : 0;
        if (jeu && !pose) rouvre = 0.55f; else if (!menu) rouvre = std::max(0.f, rouvre - std::min(float(dt), 0.05f));     // l'image se rouvre en fondu : le décor finit d'arriver
        if (ferme && ferme_depuis > 0.6f) menus->attendre(!noir ? visite->part_prete(emprises, joueur.pieds, 250) : scene_prete, L, H);
        texte.debut(L, H);
        if (aux_commandes && !monde->bandeau.chapitre && jauges.pret()) { metres(texte, jauges.etat.indices, H); libelles_verts(texte, *monde, jauges.etat, L, H); }
        if (aux_commandes && !monde->bandeau.chapitre) { if (!monde->defi_en_cours()) jauge(texte, *combat, joueur.pieds, L, jauges.pret()); messages(texte, *monde, joueur.pieds, suivi.cap, L, H, jauges.pret()); }
        if (const float v = std::max(monde->voile, std::min(1.f, rouvre / 0.35f)); jeu && !en_scene && !ferme && !menu && v > 0) {
            const float k[4] = {0, 0, 0, v};
            texte.panneau(0, 0, float(L), float(H), k);
        }
        if (menus->reglages().mesures && !en_scene && !menu) {
            std::snprintf(s, sizeof s, "%.0f IMAGES/S", ips);
            ligne(texte, 300, 14, 3, s, ips >= 28 ? BLANC : JAUNE);
        }
        if (float x, y; aux_commandes && !monde->bandeau.chapitre && !monde->sans_jauges() && mini.place(L, H, x, y)) {
            const int minutes = int(monde->heure / 60);
            std::snprintf(s, sizeof s, "%d H %02d", minutes / 60 % 24, minutes % 60);
            ligne(texte, x - texte.largeur(2, s) / 2, y - 22, 2, s);
        }
        if (infos && !en_scene && !menu && !ferme && monde->affichage() && !(jeu && scripts && monde->voile > 0.6f)) {
            if (!jeu || (monde->consigne.empty() && monde->invite.empty() && monde->conseil.empty())) {   // la consigne du jeu passe avant notre aide
                const float gauche = 16;
                if (jeu) ligne(texte, gauche, 460, 2, "DOUBLE APPUI DERRIERE   A GAUCHE : CACHER L'AIDE   A DROITE : IMAGES/S");
                if (jeu) ligne(texte, gauche, 480, 2, T_CARRE " : FRAPPER  " T_ROND " : ESQUIVER, SE COLLER AUX MURS (MAINTENIR)  " T_TRIANGLE " : TOILE");
                ligne(texte, gauche, 500, 2, jeu ? T_CROIX " : SAUT, GARDER POUR CHARGER  R : TOILE  L : SPRINT" : "MANCHES : BOUGER ET REGARDER   R/L : MONTER/DESCENDRE   CROIX : VITE");
                ligne(texte, gauche, 520, 2, jeu ? "START : MENU   BAS : TACHES   SELECT : ZOOM CARTE   HAUT : REFLEXES (JAUGE BLEUE)" : "START : MENU");
            }
        }
        texte.fin();
        if ((en_scene && projection->temps() > 1) || (jeu && pose && !menu && !en_scene && !noir && monde->passer)) pour_passer(texte, titres, *monde, L, H);
        if (parle && monde->dialogue.ouvert) { if (jauges.pret()) jauges.dialogue(L, H); dialogue(texte, titres, *monde, L, H, jauges.pret()); }
        if (menu && !parle) {
            reperes(*monde, *combat, 20000, plan);
            menus->dessiner(jeu ? joueur.pieds : cam.oeil, jeu ? std::atan2(joueur.avant.x, joueur.avant.z) : cam.cap, plan, L, H);
        }
        if (peint) { const double w = secondes(); aide.attendre(); peinture += secondes() - w; rendu.poser_peinture(); }
        dessin += secondes() - a;
        vglSwapBuffers(GL_FALSE);

        images++;
        double duree = secondes() - chrono;
        // vitaGL parcourt toute sa mémoire pour la compter : 100 ms. On ne compte donc que derrière un menu ou un écran noir ; entre deux, on tient le compte.
        const size_t pris = rendu.octets_textures + rendu.octets_sommets;
        if (!compte_a || ((menu || ferme) && secondes() - compte_a > 20)) {
            const double a = secondes();
            libre_compte = double(vglMemFree(VGL_MEM_VRAM) + vglMemFree(VGL_MEM_RAM));
            pris_compte = double(pris);
            compte_a = secondes();
            noter("memoire de la puce graphique : %.0f Ko libres, comptes en %.0f ms", libre_compte / 1024, (compte_a - a) * 1000);
        }
        const double libre_vu = libre_compte > 0 ? std::max(1024., libre_compte + pris_compte - double(pris)) : 0;
        if (duree >= 5) {
            static const char* const ETATS[] = {"SOL", "AIR", "MUR", "FIL", "COMBAT"};
            ips = float(images / duree);
            const V3 o = jeu ? joueur.pieds : cam.oeil;
            noter("%s %5.0f %4.0f %5.0f %5.1f images/s, pire %3.0f ms | jeu %4.1f ms, dessin %4.1f ms | %6d triangles %4d lots | %3d charges : preparation %3.0f ms, envoi %3.0f ms | textures %u Ko, sommets %u Ko, collisions %u Ko | libre pour la puce graphique, estime : %u Ko | tas %u Ko, au plus %u",
                  jeu ? ETATS[joueur.etat] : "VUE", o.x, o.y, o.z, ips, pire * 1000, calcul * 1000 / images, dessin * 1000 / images, rendu.compte.triangles, rendu.compte.lots, charges,
                  charges ? preparation * 1000 / charges : 0, charges ? envoi * 1000 / charges : 0, unsigned(rendu.octets_textures / 1024),
                  unsigned(rendu.octets_sommets / 1024), unsigned((terrain->collision.octets() + terrain->mobilier.octets()) / 1024), unsigned(libre_vu / 1024), octets_du_tas() / 1024, octets_du_tas(true) / 1024);
            noter("      image la plus longue : jeu %.0f ms dont scripts %.0f, envoi %.0f, dessin %.0f ; cases cachees : %d ; envoi : pire %.1f ms", detail[0] * 1000, detail[1] * 1000, detail[2] * 1000, detail[3] * 1000,
                  rendu.compte.caches, pire_envoi * 1000);
            noter("      images : %d posees, %d a l'ancienne, %d deplacees", rendu.images_posees[0], rendu.images_posees[1], rendu.images_posees[2]);
            noter("      detail : heros %.1f, camera %.1f, gestes %.1f, combat %.1f, ville %.1f, monde %.1f, peinture attendue %.1f ms par image", parts[0] * 1000 / images, parts[1] * 1000 / images,
                  parts[2] * 1000 / images, parts[3] * 1000 / images, parts[4] * 1000 / images, parts[5] * 1000 / images, peinture * 1000 / images);
            noter("      foule : %d passants, %d voitures, attendue %4.1f ms par image", foule->etat.passants, foule->etat.voitures, rue * 1000 / images);
            if (scripts) noter("      scripts : %u quartiers, %u entites, %u fils, %4.1f ms par image, %u fautes %s", unsigned(monde->scripts_actifs()), unsigned(monde->nombre_entites()), unsigned(monde->machine.nombre_fils()),
                               duree_scripts * 1000 / images, monde->machine.fautes, monde->machine.derniere_faute.c_str());
            if (scripts) noter("      effets :%s", monde->bilan_effets().c_str());
            if (monde->delit_en_cours()) noter("      delit : %s", monde->delit().c_str());
            // Trop lent deux fois de suite : on rapproche l'horizon. Longtemps à l'aise : on le rend, sans repasser par une distance qui a ramé.
            lent = pose && !menu && ips < 26 && charges == 0 ? lent + 1 : 0;
            aise = pose && !menu && ips > 29 && calcul + dessin < 0.022 * images ? aise + 1 : 0;
            if (aise >= 4 && visite->visible_a < 990 && visite->visible_a * 1.25f < trop) {
                visite->visible_a = std::min(Visite::HORIZON, visite->visible_a * 1.25f);
                visite->detail_a = std::min(Visite::DETAIL, visite->detail_a * 1.5f);
                aise = 0;
                noter("affichage retabli : horizon a %.0f m, details a %.0f m", visite->visible_a, visite->detail_a);
            }
            // La mémoire d'abord : plutôt une ville moins profonde qu'un arrêt brutal.
            const unsigned libre = unsigned(libre_vu / 1024);
            const bool serre = octets_du_tas() > TAS_PLEIN / 100 * 85 || (libre && libre < 12 * 1024);
            if (serre) noter("memoire bientot pleine : tas %u Ko, video et images %u Ko libres", octets_du_tas() / 1024, libre);
            if ((lent >= 2 || serre) && visite->visible_a > 450) {
                trop = visite->visible_a;
                visite->visible_a = std::max(450.f, visite->visible_a * 0.8f);
                visite->detail_a = std::max(60.f, visite->detail_a * 0.67f);
                lent = 0;
                noter("affichage allege : horizon a %.0f m, details a %.0f m", visite->visible_a, visite->detail_a);
            }
            images = charges = 0;
            preparation = envoi = dessin = calcul = rue = duree_scripts = pire = pire_envoi = peinture = 0;
            for (double& q : parts) q = 0;
            std::fill(au_debut, au_debut + 4, 0.);
            chrono = secondes();
        }
    }
    atelier->etat.store(Atelier::FIN, std::memory_order_release);
    fin_son.store(true, std::memory_order_release);
    aide.fermer();
    for (SceUID f : {fil, fils_son[0], fils_son[1]}) if (f >= 0) sceKernelWaitThreadEnd(f, nullptr, nullptr);
    if (sonore) noter("son : reserves vides %d fois", melangeur->manques.load());
    if (monde->a_garder) menus->garder(menus->courant, ici());
    journal.fin = true;
    if (fil_du_journal >= 0) sceKernelWaitThreadEnd(fil_du_journal, nullptr, nullptr);
    journal.ouvert = false;
    noter("fin normale");
    sceKernelExitProcess(0);
    return 0;
}

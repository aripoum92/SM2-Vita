// Films du jeu, convertis en .mp4 par tools/films.py et copiés dans ux0:data/sm2vita/films/.
#pragma once
#include <string>

namespace sm2 {

struct FilmInfos {
    int images = 0;                            // images montrées
    unsigned memoire = 0;                      // plus haut total demandé par le lecteur pour ses images, en octets
    int blocs = 0, empruntes = 0;              // morceaux pris à la console, et à vitaGL faute de mieux
    int refus = 0;                             // dernier refus de la console pour un morceau
    double attente = 0;                        // secondes avant la première image
    int erreur = 0;                            // code de la console, 0 si tout va bien
    const char* etape = "";                    // où cela s'est arrêté
};

// Joue DOSSIER/<nom en minuscules>.mp4 en plein écran jusqu'au bout, ou jusqu'à Croix ou Start si `passable`.
// Rend faux, sans rien changer à l'écran, si le fichier manque ou si le lecteur refuse : le jeu continue sans film.
// À appeler dans le fil qui dessine, entre deux images ; le son du jeu doit être en pause (le film ouvre sa propre sortie).
bool jouer_film(const std::string& dossier, const std::string& nom, bool passable = true, FilmInfos* infos = nullptr);

}  // namespace sm2

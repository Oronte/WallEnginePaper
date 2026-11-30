#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace lwe {

// Parallaxe 2.5D d'une image a partir d'une carte de profondeur fournie a cote d'elle (logique pure, testee).
//   photo.jpg  +  photo_depth.png  (ou photo.depth.png) : clair = proche, sombre = loin (convention MiDaS /
//   Depth Anything) ; « Inverser la profondeur » pour une carte de distances (clair = loin).

// Carte de profondeur associee a une image, ou chemin vide.
std::filesystem::path FindDepthMap(const std::filesystem::path& image);

// Vrai si `file` est la carte de profondeur d'une autre image du meme dossier (a ne pas lister comme fond).
bool IsDepthMapFile(const std::filesystem::path& file);

// Prepare une carte (valeurs quelconques, w x h) pour le rendu :
//  - etirement des valeurs entre les centiles 1 % et 99 % vers [0, 1], inversion eventuelle ;
//  - dilatation des zones proches (`dilateRadius` pixels) : le premier plan deborde legerement sur le fond,
//    si bien que l'etirement inevitable aux bords d'un objet tombe dans le fond flou et non sur l'objet ;
//  - flou (deux passes de boite separables, `blurRadius` pixels) : pas de marches entre deux profondeurs.
void PrepareDepth(std::vector<float>& depth, uint32_t width, uint32_t height, bool invert, int dilateRadius,
                  int blurRadius);

// Zoom qui garantit qu'aucun bord n'apparait quand un point se deplace d'au plus `shift` (fraction de l'image)
// fois l'ecart a la profondeur de mise au point `focus`.
float DepthCoverZoom(float shift, float focus);

// Nombre de pas de la recherche de relief pour un deplacement maximal de `maxShiftPixels` pixels.
int DepthSearchSteps(float maxShiftPixels);

}  // namespace lwe

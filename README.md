# WallEnginePaper

Moteur de fonds d'écran animés **natif et 100 % local** pour Windows 10/11 : C++20, Win32, Direct3D 11,
interface Dear ImGui. Aucun réseau, aucun compte, aucune télémétrie. Un seul `.exe` (CRT statique) + `assets/`.

[![CI](https://github.com/Oronte/WallEnginePaper/actions/workflows/ci.yml/badge.svg)](https://github.com/Oronte/WallEnginePaper/actions/workflows/ci.yml)

| | | |
|---|---|---|
| ![Coucher synthwave](docs/images/synthwave.png) | ![Nébuleuse pulsée](docs/images/nebuleuse.png) | ![Réaction-diffusion](docs/images/reaction_diffusion.png) |
| *Coucher synthwave* (réactif au son) | *Nébuleuse pulsée* (réactif au son) | *Réaction-diffusion* (multi-passes) |
| ![Océan au crépuscule](docs/images/ocean.png) | ![Géode](docs/images/geode.png) | ![Sphère audio](docs/images/sphere.png) |
| *Océan au crépuscule* | *Géode* | *Sphère audio* (web, WebGL2) |

![Bibliothèque](docs/images/ui-bibliotheque.png)

| ![Éditeur de shader](docs/images/ui-editeur.png) | ![Écran de verrouillage](docs/images/ui-verrouillage.png) |
|---|---|
| *Éditeur de shader, aperçu en direct* | *Écran de verrouillage* |
| ![Paramètres](docs/images/ui-parametres.png) | ![Automatisation](docs/images/ui-automatisation.png) |
| *Paramètres rangés par catégorie* | *Planification et profils* |

Captures produites par l'application elle-même (`--capture`, `--capture-ui`).

## Fonctionnalités

| Domaine | Ce qui est proposé |
|---|---|
| Types de fonds | shaders HLSL (style Shadertoy, multi-passes), vidéos (décodage GPU), images et GIF animés, pages web locales (WebView2) |
| Son | capture de ce que joue le PC (jamais le micro), 64 bandes, graves / médiums / aigus, beats et tempo, gain automatique |
| Relief | parallaxe 2.5D d'une image à partir de sa carte de profondeur (bords soignés, mouvement automatique) |
| Multi-écran | un fond par écran ou un fond étendu, DPI par écran, pauses par écran |
| Changements | playlist, transitions (fondu, dissolve, balayage, zoom), historique (fond précédent) |
| Automatisation | raccourcis globaux, plages horaires, lever / coucher du soleil (calcul local), thème clair / sombre, profils (jeu, travail, batterie, par application) |
| Effets | aberration chromatique, flou, bloom, vignettage, grain, balayage ; pluie, neige, lucioles, poussière ; ondulations et traînée au curseur |
| Intégration | morceau en cours (contrôle multimédia de Windows), processeur / mémoire / GPU / batterie, couleur d'accent — pour les fonds web |
| Création | éditeur de shader intégré (coloration, erreurs à la ligne, aperçu en direct), rechargement à chaud, modèle commenté |
| Partage | paquets `.wep` : export, import sécurisé, glisser-déposer, double-clic |
| Écran de verrouillage | une image choisie, ou une capture du fond du bureau à chaque changement ; image d'origine rétablissable |
| Interface | barre latérale, aperçu en direct, application en un clic, animations, confettis et petits sons (désactivables) |
| Confort | français / anglais, HDR (scRGB 16 bits, optionnel), mouvement réduit, zone de notification |
| Sobriété | pause plein écran / maximisé / batterie / écran verrouillé, boucle au repos pour les fonds fixes, 0 % CPU en pause |

## Installation

Depuis les [Releases](https://github.com/Oronte/WallEnginePaper/releases) :

- **`WallEnginePaper-x.y.z-setup.exe`** : installation pour l'utilisateur courant, sans droits administrateur
  (`%LOCALAPPDATA%\Programs\WallEnginePaper`), raccourci dans le menu Démarrer, icône de bureau et lancement au
  démarrage au choix. La désinstallation ferme l'application, retire la clé `Run` et l'association `.wep` ; la
  configuration et les fonds importés (`%APPDATA%\WallEnginePaper`) sont conservés.
- **`WallEnginePaper-x.y.z-portable.zip`** : décompresser n'importe où et lancer `WallEnginePaper.exe`.
- `WallEnginePaper-x.y.z-symbols.zip` : `WallEnginePaper.pdb`, pour lire un rapport de plantage.

Prérequis : Windows 10 ou 11 64 bits, carte Direct3D 11 ; runtime WebView2 (déjà présent sur Windows 11) pour
les fonds web seulement. Ou compiler soi-même : voir [Compilation](#compilation).

## Lancer

L'exécutable compilé : `build\vs2026\Release\WallEnginePaper.exe` (garder le dossier `assets` à côté).

- Lancement manuel : ouvre la fenêtre WallEnginePaper.
- Démarrage de Windows : activé par défaut (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, option
  `--minimized`). L'application démarre alors discrètement dans la zone de notification. Désactivable dans
  *Paramètres › Démarrage*.
- Fermer la fenêtre laisse l'application tourner dans la zone de notification (fenêtre et ressources GPU de
  l'interface libérées). Clic sur l'icône : rouvrir ; clic droit : Pause, Muet, Fond suivant, Étendre, FPS,
  Quitter.
- Relancer l'exe alors qu'il tourne déjà rouvre simplement sa fenêtre.

| Option | Effet |
|---|---|
| `--minimized` | démarre sans ouvrir la fenêtre |
| `--wallpaper <fichier>` | force un fond sur tous les écrans pour cette session |
| `--exit-after <s>` | s'arrête proprement après *s* secondes (tests) |
| `--quit` | ferme l'instance en cours |
| `--no-autopause` | ignore les pauses plein écran / maximisé / batterie pour cette session (mesures) |
| `--audio-debug` | force la capture audio et résume le signal chaque seconde dans le journal |
| `--next-every <s>` | passe au fond suivant toutes les *s* secondes (tests des transitions ; modifie la config) |
| `--gpu-timing` | ajoute l'utilisation GPU du processus (moteurs 3D et décodage vidéo, compteurs « GPU Engine ») à la ligne `Regime etabli` |
| `--import <fichier>` | importe un fond ou un paquet `.wep` (double-clic) ; transmis à l'instance en cours |
| `--ui-tab <onglet>` | ouvre la fenêtre sur un onglet (`bibliotheque`, `ecrans`, `verrouillage`, `playlist`, `automatisation`, `editeur`, `parametres`) |
| `--edit <fichier.hlsl>` | ouvre ce shader dans l'éditeur |
| `--capture-ui <png>` | capture de la fenêtre après `--capture-delay` |
| `--capture <png>` | enregistre une image du premier écran après `--capture-delay <s>` (4 s), réduite à `--capture-width <px>` (960 ; 0 = taille réelle) ; fonds web compris (WebView2 `CapturePreview`) |
| `--force-hdr` | sortie scRGB 16 bits même sur un écran SDR, et contrôle de la conversion d'un pixel dans le journal (tests) |

`tools/bench.sh [secondes] [fonds...]` lance chaque fond avec `--no-autopause --exit-after` et affiche la ligne
`Regime etabli` du journal (FPS et CPU par seconde, mesurés après 5 s pour exclure le chargement). Mesures :
`docs/bench-*.txt`.

## Interface

Barre latérale à gauche (Bibliothèque, Playlist, Éditeur · Écrans, Écran de verrouillage · Automatisation,
Paramètres), en haut le titre de la page avec une phrase d'aide et les commandes rapides (sourdine, fond suivant,
pause), en bas de la barre le bouton **Faire un don** et l'état du rendu.

- **Bibliothèque** : grille de miniatures (rendues par le moteur), recherche, filtres par type, import de
  fichiers ou de dossiers `project.json`. **Appliquer en un clic** : survoler une carte fait apparaître un bouton
  lecture au centre de la vignette (double-clic aussi) ; un simple clic sélectionne le fond, clic droit pour un écran
  précis, l'export ou l'éditeur. Panneau latéral : aperçu en direct (interactif à la souris), écran cible,
  boutons *Écran de verrouillage* et *Modifier*, réglages en temps réel et effets, réinitialisation.
- **Écrans** : schéma des écrans à l'échelle avec leur fond, mode « un fond par écran » ou « étendu ».
- **Écran de verrouillage** : voir [plus bas](#écran-de-verrouillage).
- **Playlist** : rotation automatique (intervalle, ordre aléatoire, changement au démarrage, sélection des fonds,
  transition propre à la playlist).
- **Automatisation** : planification (plages horaires, lever / coucher du soleil, thème clair / sombre) et profils
  (choix manuel, profil sur batterie, règles par application au premier plan, éditeur de profils).
- **Éditeur** : éditeur de shader avec aperçu en direct (voir [Éditeur intégré](#éditeur-intégré)).
- **Paramètres**, par catégorie : *Général* (langue, interface, accessibilité, démarrage), *Affichage* (FPS,
  qualité, HDR, transitions), *Audio*, *Raccourcis*, *Économie d'énergie* (pauses automatiques), *Bibliothèque*
  (dossiers, association `.wep`, intégration système), *À propos* (soutien, dépannage).

**Ressenti (« juice »)** : la sélection de la barre latérale glisse avec un léger rebond, les pages apparaissent
en fondu, les cartes se soulèvent au survol et zooment leur vignette, appliquer un fond fait jaillir des confettis
et fait briller la carte, les cases à cocher sont des interrupteurs animés, les boutons ont un halo et une onde au
clic, les notifications glissent depuis le bas avec une barre de temps, le cœur du bouton de don bat. De petits sons
(clic, interrupteur, arpège à l'application, souffle au fond suivant) sont **synthétisés en mémoire** au lancement,
sans fichier. Tout se règle dans *Paramètres › Général › Interface* et s'arrête en mode « animations réduites ».
Coût : nul fenêtre fermée ; fenêtre ouverte, l'interface était déjà redessinée à chaque image.

**Faire un don** : ouvre https://www.paypal.me/orontesol dans le navigateur, uniquement sur clic. L'application
elle-même ne se connecte toujours à rien.

## Écran de verrouillage

Windows ne laisse **aucune application dessiner sur l'écran de verrouillage** : seule une image fixe peut y être
posée. Onglet *Écran de verrouillage* :

- **Ne rien changer** : Windows garde son image (ou « Windows à la une »).
- **Une image de mon choix** : *Choisir une image…* (PNG, JPEG, BMP), ou *Utiliser* le fond sélectionné dans la
  Bibliothèque : une image est envoyée telle quelle, un fond animé est capturé sur l'écran qui l'affiche. Aussi
  depuis le bouton *Écran de verrouillage* du panneau de la Bibliothèque.
- **Suivre le fond du bureau** : 3 s après chaque changement de fond sur l'écran principal (transition terminée),
  une capture en pleine résolution est envoyée à Windows ; une image fixe est envoyée directement.
- **Rétablir l'image d'origine** : la première fois, l'image de Windows est copiée dans
  `%APPDATA%WallEnginePaperlockscreen`. Pour réactiver « Windows à la une » : *Réglages Windows de l'écran de
  verrouillage* (ouvre `ms-settings:lockscreen`).

API WinRT `Windows.System.UserProfile.LockScreen.SetImageFileAsync` (sans droits administrateur), appelée sur un
thread dédié pour ne jamais bloquer l'interface ; un aperçu montre l'image envoyée avec l'heure par-dessus.

## Langue, HDR et DPI

- **Langue** : français ou anglais, la langue de Windows par défaut (`GetUserDefaultUILanguage` : français si
  l'interface de Windows est en français, anglais sinon), modifiable dans *Paramètres › Langue* sans redémarrer
  (interface, zone de notification, notifications, boîtes de dialogue). Les traductions sont compilées dans
  l'exécutable (`src/i18n/English.inc`, la chaîne française sert de clé : un texte non traduit reste lisible).
- **DPI** : *Per-Monitor v2* (manifeste). Chaque surface est créée à la taille physique de son écran ; la fenêtre
  suit l'échelle de l'écran où elle se trouve (`WM_DPICHANGED` : polices et marges recalculées). Le DPI de chaque
  écran est indiqué dans l'onglet *Écrans*.
- **HDR** : sur un écran en HDR, Windows convertit lui-même l'image sRGB du fond (couleurs justes, blanc réglé par
  le curseur « luminosité du contenu SDR » de Windows) : rien n'est délavé, sans réglage. L'option *Sortie HDR*
  rend le fond dans une swap chain **scRGB 16 bits flottants** (`R16G16B16A16_FLOAT`,
  `DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709`) : l'image est linéarisée puis mise à l'échelle du même blanc SDR
  (`DISPLAYCONFIG_SDR_WHITE_LEVEL`), sans écrêtage par le passage en 8 bits. Écran SDR : sortie sRGB 8 bits
  habituelle, quelle que soit l'option. Vérifié avec `--force-hdr` (pixel sRGB 0,267 → scRGB 0,0578, valeur
  attendue exacte) ; non testé sur un véritable écran HDR.

## Partage : paquets `.wep`

Un paquet `.wep` est une archive zip : fichiers du fond, `project.json` (titre, type, fichier principal, aperçu)
et réglages / effets du moment (`"settings"`, `"effects"`).

- **Exporter** : clic droit sur un fond › *Exporter en paquet .wep…*. Un projet (web, dossier `project.json`) part
  en entier ; un shader part avec ses `#include` et images de canaux ; l'aperçu est celui du projet ou la
  miniature rendue par le moteur. Les médias déjà compressés sont stockés tels quels, le texte est compressé.
- **Importer** : bouton *Importer*, **glisser-déposer** sur la fenêtre (fichiers, dossiers, paquets), ou
  **double-clic** sur un `.wep` si l'association est activée (*Paramètres › Bibliothèque*, clés de
  `HKCU\Software\Classes` seulement, retirées en décochant). Si l'application tourne déjà, le chemin lui est
  transmis (`WM_COPYDATA`) ; sinon elle démarre et ouvre la Bibliothèque.
- **Sécurité** : noms d'entrée refusés s'ils sont absolus, contiennent un lecteur, `..`, `:` (flux alternatif),
  des caractères interdits, un nom de périphérique (`CON`, `NUL`…) ou finissent par un point ; 5 000 fichiers et
  2 Gio décompressés au plus ; ratio de compression > 200 refusé au-delà de 10 Mio (bombe zip) ; tailles réelles
  plafonnées à l'extraction (les tailles annoncées peuvent mentir) ; archives chiffrées refusées ; `project.json`
  validé (type connu, fichier principal présent). Extraction dans un dossier temporaire **de la bibliothèque**,
  renommé seulement si tout a réussi : un paquet refusé ne laisse rien.
- Zip : [miniz](https://github.com/richgel999/miniz) 3.0.2 (un fichier C, licence MIT), téléchargé par CMake avec
  empreinte SHA-256 vérifiée.

## Effets superposables et interaction

Réglables **par fond** dans le panneau latéral de la Bibliothèque (*Effets et interaction*, avec réinitialisation)
et visibles en direct dans l'aperçu (cliquer dans l'aperçu déclenche une ondulation). Shaders, vidéos et images ;
pas les fonds web (WebView2 compose lui-même son contenu).

- **Post-effets**, appliqués dans l'ordre choisi (flèches haut / bas) : aberration chromatique, flou gaussien
  (deux passes séparables), bloom (seuil doux, mi-résolution), vignettage, grain film, lignes de balayage.
- **Particules** dessinées par-dessus, procédurales (aucun tampon de particules) : pluie sur vitre (gouttes en
  lentille qui réfractent le fond, reflet, bord sombre, gouttes qui glissent), neige, lucioles, poussière dans des
  rayons de lumière. Réaction au son (graves, beats) et à la souris (la neige s'écarte, les lucioles sont
  attirées, la poussière tourbillonne, la pluie s'efface sous le curseur), réglables.
- **Souris** : ondulations au clic sur le bureau (déformation radiale de l'image finale, 8 au plus, 1,6 s) et
  traînée lumineuse qui suit le curseur (couleur réglable), à partir de `InputForwarder`.
- **Coût** : sans aucun effet, le fond est dessiné directement dans la swap chain (zéro passe, zéro texture).
  Avec effets : le fond dessine dans une texture de scène (jamais écrasée, pour qu'une image fixe n'ait pas à être
  redessinée), chaque effet actif ajoute une passe plein écran, puis une passe finale écrit dans la swap chain.
  Un effet statique (ex. vignettage sur une image) garde la boucle au repos ; grain et particules redessinent
  à chaque image. Textures libérées en pause. Mesuré : aurora 4,2 % → 7,5 % de GPU avec aberration, bloom,
  vignettage, grain et pluie (`docs/bench-phase5.txt`).

## Parallaxe 2.5D (carte de profondeur)

Une image accompagnée de sa **carte de profondeur** devient un décor en relief : chaque plan suit la souris selon sa
distance, le premier plan glisse devant le fond.

- **Fichiers** : `photo.jpg` + `photo_depth.png` (ou `photo.depth.png`) dans le même dossier, en niveaux de gris,
  **clair = proche** (convention de MiDaS / Depth Anything), 8 ou 16 bits, n'importe quelle taille (ramenée à
  1024 px). La carte n'apparaît pas comme un fond à part ; elle suit l'image à l'import et dans les paquets `.wep`.
  Exemple livré : **Vallée en relief** (`assets/images/vallee`, généré par `tools/gen-depth-demo.js`).
- **Réglages** (panneau latéral, visibles seulement si une carte est trouvée) : relief activé, intensité du relief,
  plan immobile (profondeur qui ne bouge pas : 0 = fond, 1 = premier plan), mouvement automatique (lente orbite en
  huit, sans souris), inversion (carte claire = loin). La *parallaxe souris* règle la réponse au curseur.
- **Rendu** : pour chaque pixel, recherche du point de l'image qui y arrive (« parallax occlusion mapping » : couches
  parcourues du premier plan vers le fond, 8 à 64 pas selon l'amplitude, puis interpolation). **Bords** : la carte
  est préparée au chargement (plage étirée entre les centiles 1 et 99 %, premier plan dilaté de ~0,4 %, puis
  adoucie) : l'étirement inévitable derrière un objet tombe dans le fond et non sur l'objet ; un zoom calculé
  d'après les réglages (jamais d'après la souris) garantit qu'aucun bord de l'image n'apparaît.
- **Coût** : comme une image ordinaire, rien n'est redessiné tant que la souris ne bouge pas (boucle au repos). Avec
  le mouvement automatique, une image par trame : 60 FPS, ~3 % d'un cœur et ~2,6 % de GPU (RTX 3080, 2 écrans
  1080p, `docs/bench-phase9.txt`).
- **Obtenir une carte** : l'application ne calcule pas la profondeur et ne télécharge rien. Une carte se produit à
  part, par exemple avec un modèle d'estimation de profondeur (Depth Anything, MiDaS) exécuté soi-même, un logiciel de
  retouche qui exporte une carte de profondeur, ou la passe Z d'un rendu 3D (Blender : *Mist* ou *Z* normalisé,
  inversé pour que le proche soit clair).

## Contrôle et confort

- **Raccourcis clavier globaux** (`RegisterHotKey`, actifs même fenêtre fermée), modifiables dans *Paramètres ›
  Raccourcis clavier* (clic puis combinaison ; Échap annule, Retour arrière efface) :

  | Action | Par défaut |
  |---|---|
  | Fond suivant | Ctrl + Alt + → |
  | Fond précédent | Ctrl + Alt + ← |
  | Pause / reprise | Ctrl + Alt + P |
  | Muet | Ctrl + Alt + M |
  | Afficher / masquer la fenêtre | Ctrl + Alt + W |

  Conflits signalés : même combinaison pour deux actions, ou combinaison déjà prise par une autre application.
  Une combinaison sans Ctrl / Alt / Maj / Win n'est acceptée que pour F13–F24, Pause et les touches multimédia.
- **Fond précédent** : historique par écran (20 fonds), sinon ordre de rotation à rebours.
- **Planification** (onglet *Automatisation*, prioritaire sur la playlist) :
  - plages horaires (pas de 15 min, une plage peut passer minuit, hors plage le fond reste celui choisi) ;
  - lever et coucher du soleil calculés localement (algorithme du NOAA, précision ~1 min) à partir d'une latitude
    et d'une longitude saisies à la main, avec décalages ; soleil de minuit et nuit polaire gérés ;
  - thème clair / sombre de Windows (`AppsUseLightTheme`, suivi en direct via `WM_SETTINGCHANGE`).
  Le fond n'est imposé qu'au changement de créneau : un choix manuel reste en place jusqu'au créneau suivant.
- **Profils** : *Gaming* (30 FPS, qualité 75 %, muet, pause si maximisé), *Travail* (30 FPS, volume 30 %),
  *Batterie* (15 FPS, qualité 50 %, ralenti plutôt qu'arrêté sur batterie), plus des profils personnalisés
  (FPS, qualité, règles de pause, volume, muet). Priorité : règle de l'application au premier plan (ex.
  `game.exe`), puis profil « sur batterie », puis profil choisi ; bascule après ~1 s de stabilité.
- **Accessibilité** : « Afficher les animations dans Windows » est respecté (`SPI_GETCLIENTAREAANIMATION`, suivi en
  direct). Mode réduit (automatique, toujours ou jamais) : 15 FPS au plus, ni parallaxe ni transition.
- **Zone de notification** : Fond précédent, Planification (case à cocher), sous-menu Profil.

## Transitions

Au changement de fond (manuel, playlist, « fond suivant », planification), l'ancien et le nouveau fond sont rendus
chacun dans une `RenderTexture` puis composés par un shader de transition : **fondu**, **dissolve** (bruit
fractal avec liseré lumineux), **balayage** (direction tirée au hasard, bord adouci), **zoom et fondu**, ou
**aléatoire**. Durée de 0 à 3 s (0 = coupe nette). Réglage global dans *Paramètres › Transitions*, réglage
propre dans *Playlist*.

- L'ancien fond n'est libéré qu'à la fin de la transition, ainsi que les deux textures intermédiaires (aucune
  VRAM conservée au repos).
- Réappliquer le même fond (réglage réinitialisé, nouvel essai) ne déclenche jamais de transition : une vidéo n'est
  donc jamais décodée deux fois inutilement (et un même fichier vidéo reste partagé entre écrans).
- Un fond web s'affiche lui-même (WebView2) : passage en coupe nette s'il est l'ancien ou le nouveau fond.
- Une surface mise en pause pendant une transition la termine immédiatement.

## Types de fonds

| Type | Fichiers | Moteur | Réglages |
|---|---|---|---|
| Shader | `.hlsl` | HLSL temps réel style Shadertoy | vitesse, teinte, couleur, luminosité, parallaxe, `@param` |
| Vidéo | `.mp4`, `.webm`, `.mkv`, `.mov`, `.avi`, `.wmv` | Media Foundation (Media Engine), décodage **GPU** (D3D11VA), trames copiées en VRAM | vitesse de lecture, ajustement, parallaxe, teinte, couleur, luminosité |
| Image | `.png`, `.jpg`, `.bmp`, `.webp`, `.gif` (animé) | WIC ; GIF recomposés image par image ; relief 2.5D si une carte de profondeur accompagne l'image | ajustement, parallaxe (1 par défaut), vitesse des GIF, relief… |
| Web | `index.html` (+ `project.json`) | Microsoft WebView2 | section `properties` du `project.json` |

- **Vidéo** : boucle continue ; une même vidéo affichée sur plusieurs écrans (ou dans l'aperçu) n'est décodée
  et entendue qu'**une fois**. En pause prolongée, le décodeur est libéré et la lecture reprend au même endroit.
  Ajustement « remplir », « adapter » ou « étirer ». Les codecs disponibles sont ceux de Windows (H.264 et
  HEVC/VP9/AV1 selon les extensions installées).
- **Image / vidéo** : rien n'est redessiné tant que l'image ne change pas (nouvelle trame, mouvement de
  parallaxe, réglage) : une image fixe ne coûte quasiment rien.
- **Web, 100 % local** : le dossier du fond est servi sur un domaine virtuel (`https://wallpaper.example/`) ;
  toute requête ou navigation vers l'extérieur est bloquée (et journalisée), les services réseau du navigateur
  (mises à jour de composants, synchronisation, SmartScreen…) sont coupés. Profil : `%LOCALAPPDATA%\WallEnginePaper\WebView2`.
  Les icônes du bureau captant la souris, les mouvements et clics sont rejoués dans la page (`pointermove`,
  `mousemove`, `mousedown`, `mouseup`, `click`) et exposés par l'objet `window.wallEnginePaper` (voir
  [API JavaScript](#api-javascript-des-fonds-web)).

  Morceau en cours : `GlobalSystemMediaTransportControlsSessionManager` (C++/WinRT, thread dédié) — tout lecteur
  qui s'affiche dans le contrôle multimédia de Windows (Spotify, navigateurs, lecteur Windows…). Statistiques :
  `GetSystemTimes`, `GlobalMemoryStatusEx`, compteurs PDH « GPU Engine » (moteurs 3D) et « GPU Adapter Memory »,
  `GetSystemPowerStatus`. Thème : `AppsUseLightTheme` et couleur d'accent DWM, poussés au chargement et à chaque
  changement. Désactivables dans *Paramètres › Intégration système*. Rien n'est envoyé hors du PC ; le journal ne
  contient ni titre ni artiste.

  Fonds d'exemple : **Now Playing** (`assets/web/nowplaying` : pochette floutée en fond avec fondu croisé, titre,
  progression, spectre en miroir, pulsation au beat, mode démonstration sans musique) et **Widgets**
  (`assets/web/widgets` : grande horloge, date, jauges processeur / mémoire / graphique / batterie, thème clair ou
  sombre et couleur d'accent de Windows).

  `project.json` d'un fond web (exemple complet : `assets/web/constellation`) :

  ```json
  { "title": "Constellation", "type": "web", "file": "index.html", "preview": "preview.png",
    "properties": { "count": { "type": "slider", "label": "Étoiles", "value": 220, "min": 40, "max": 600 },
                    "color": { "type": "color", "value": [0.55, 0.42, 1.0] },
                    "attract": { "type": "bool", "value": true } } }
  ```

En cas d'échec (codec manquant, fichier illisible, runtime WebView2 absent), le fond est réessayé une fois puis
remplacé par le shader de secours, avec une notification.

## Compilation

Prérequis : Visual Studio 2022 (17.8+) ou 2026 avec « Développement Desktop C++ », CMake ≥ 3.26.
Les dépendances (nlohmann/json, Dear ImGui, SDK WebView2, miniz) sont téléchargées une fois par CMake, empreinte
SHA-256 vérifiée. Le Release produit aussi `WallEnginePaper.pdb` (même binaire) pour lire les rapports de plantage.

```powershell
cmake --preset vs2022            # ou vs2026
cmake --build --preset vs2022-release
```

**CI** (GitHub Actions, `.github/workflows/ci.yml`) : à chaque push sur `main` et à chaque pull request, compilation
Release et `ctest` sur `windows-latest`, dépendances mises en cache (clé : empreinte de `cmake/Dependencies.cmake`).

**Release** (`.github/workflows/release.yml`) : pousser un tag `vX.Y.Z` compile, teste, puis `tools/package.ps1`
produit le zip portable, le zip des symboles et l'installateur Inno Setup (`installer/WallEnginePaper.iss`),
attachés à une GitHub Release (notes : `docs/release-notes.md`). Lancé à la main (*Run workflow*), il fait de même
sans publier (artefacts seulement). Localement, sans installateur :

```powershell
powershell -File tools/package.ps1 -BuildDir build/vs2026/Release -Version 2.0.0   # dist/
```

La CI est le seul endroit où du réseau est utilisé en dehors du téléchargement des dépendances ; l'application
n'en utilise jamais.

## Arborescence

```
CMakeLists.txt, CMakePresets.json, cmake/      Build, dépendances FetchContent, version
.github/workflows/                           CI (build + tests) et Release (tag v*)
installer/WallEnginePaper.iss                Installateur Inno Setup ; tools/package.ps1 : zip portable, symboles, installateur
res/                                         app.ico (multi-tailles), logo.png, manifeste, ressources
assets/shaders/                              aurora, plasma_spectrum, starfield + pack (ondes_de_choc, tunnel_spectral,
                                             synthwave, nebuleuse, reaction_diffusion, encre, ocean, geode)
src/
  main.cpp
  app/AppServices.h            Interface lue/pilotée par l'UI (découplage UI ⇄ moteur)
  app/Application.*            Boucle cadencée (fonds + UI), surfaces, pauses, playlist, tray
  audio/                       AudioCapture (WASAPI loopback), SpectrumAnalyzer (FFT 64 bandes, zones),
                               BeatDetector (beats, tempo)
  i18n/                        Tr / TrFormat, langue (auto, fr, en), English.inc (traductions)
  core/                        Log, chemins (%APPDATA%\WallEnginePaper), UTF-8/16, RAII Win32
  config/                      AppConfig + JSON, ConfigManager (sauvegarde atomique différée)
  desktop/                     DesktopHost (WorkerW classique + 24H2), écrans, MonitorContext (surface)
  input/InputForwarder.*       Curseur global sans hook
  library/Library.*            Catalogue local (assets, fonds importés, dossiers, project.json)
  library/Package.*            Paquets .wep : export, import sécurisé (miniz)
  system/FileAssociation.*     Association .wep (HKCU)
  render/                      Device D3D11 partagé, FrameLimiter, RenderTexture, TextureLoader (WIC),
                               TransitionRenderer (shader de transition), TextureWriter (captures PNG),
                               EffectsRenderer (post-effets, particules, ondulations, traînée),
                               HdrOutput (écran HDR, blanc SDR, conversion sRGB → scRGB)
  effects/Interaction.*        Ondulations et traînée du curseur (logique pure)
  system/Autostart.*           Clé Run de l'utilisateur
  system/LockScreen.*          Écran de verrouillage (WinRT, thread MTA dédié)
  system/SystemInfo.*          Thème clair/sombre, animations Windows, couleur d'accent, application au premier plan
  system/MediaSession.*        Morceau en cours (SMTC, C++/WinRT) ; system/SystemStats.* CPU, RAM, GPU (PDH), batterie
  control/                     SunTimes (NOAA), Scheduler, Profiles (réglages effectifs), HotkeyManager
  watchdog/PerformanceWatchdog.*  Plein écran / maximisé par écran, batterie, mode présentation
  wallpaper/IWallpaperBackend.h, WallpaperFactory.*   Contrat commun, fabrique
  wallpaper/shader/            ShaderBackend (HLSL style Shadertoy)
  wallpaper/media/             MediaCompositor : ajustement, parallaxe, couleur (images et vidéos)
  wallpaper/scene/             SceneBackend (images), GifAnimation (GIF animés), DepthMap (parallaxe 2.5D)
  wallpaper/video/             VideoPlayer (Media Engine partagé), VideoBackend, VideoThumbnail
  wallpaper/web/               WebBackend (WebView2 verrouillé en local + pont JS)
  ui/                          ControlPanel (fenêtre + ImGui), ControlPanelViews, ShaderEditor, UiStyle, TrayIcon,
                               Juice (animations, ressorts, particules, sons synthétisés),
                               FileDialogs
  core/FileWatcher.*           Surveillance de dossier (ReadDirectoryChangesW, asynchrone)
  wallpaper/shader/ShaderSource.*  Annotations (@param, @buffer, @channel), messages du compilateur
assets/images/vallee/          Vallée en relief (image + carte de profondeur, tools/gen-depth-demo.js)
assets/web/                    constellation, nowplaying, widgets, sphere (WebGL2), orbites (Canvas)
tests/                         Tests (ctest)
```

## Fonds réactifs au son

- **Capture** : WASAPI « loopback » sur la sortie audio par défaut : uniquement ce que le PC envoie aux
  haut-parleurs (jamais le micro), analysé localement. Thread dédié, suit le changement de sortie (casque…).
- **Analyse** : FFT de 2048 échantillons (fenêtre de Hann), nouvelle analyse tous les 512 échantillons
  (~94/s), 64 bandes normalisées en dB (compensation +3 dB/octave), attaque rapide, relâchement lent.
  Au-dessus d'environ 1 kHz les bandes sont logarithmiques ; en dessous, une bande par bin de FFT. Graves :
  bandes 0 à 9 (~20–260 Hz), médiums 10 à 48 (~260 Hz–3,9 kHz), aigus 49 à 63.
- **Gain automatique** (activé par défaut) : une source calme est remontée jusqu'à +18 dB (enveloppe RMS lente,
  ~4 s), jamais atténuée, gelée pendant les silences pour éviter un sursaut à la reprise.
- **Validation** : sinusoïdes (100 Hz, 1 kHz, 8 kHz), bruit rose et kick à 120 BPM joués réellement et relus en
  loopback avec `--audio-debug` : bonne bande, bruit rose plat (~0,5 sur les trois zones), retour à 0 en moins
  d'une seconde de silence, latence estimée < 50 ms (fenêtre de 43 ms + sondage de 10 ms). Une capture
  interrompue (périphérique désactivé, format de mixage modifié) est rouverte automatiquement.
- **Graves / médiums / aigus** : trois zones par fréquence (~20–250 Hz, 250 Hz–4 kHz, 4–16 kHz), mélange du
  maximum et de la moyenne des bandes, lissées par une attaque et un relâchement réglables (10 ms / 200 ms).
- **Beat et tempo** : flux spectral « SuperFlux » (hausse du spectre en dB par rapport au maximum des bins voisins
  de l'analyse précédente, graves pondérés ×1, médiums ×0,4, aigus ×0,1) ; un beat est un pic local au-dessus d'un
  seuil adaptatif (moyenne + 1,5 σ sur 1,5 s, 2 × la moyenne, 30 % des attaques fortes des 3 dernières secondes,
  divisés par la sensibilité). Tempo : autocorrélation de la nouveauté sur 6 s, 2 fois par seconde, pondérée
  autour de 120 BPM (évite les erreurs d'octave), interpolation parabolique, changement confirmé deux fois ;
  oublié après 5 s sans beat. L'intensité vaut 1 au beat et décroît sur un quart de période.
  Mesuré en loopback réel : kick à 120 BPM → 119,8 BPM, kick à 128 BPM → 127,9 BPM (en ~3 s), bruit rose → aucun beat.
- **Utilisation** : shaders (`iBass`, `iMid`, `iTreble`, `iBeat`, `iBpm`, `iBeatTime`, `iBeatCount`,
  `AudioBand(i)`, `AudioSample(x)`, `iAudioLevel`), fonds web (`wep.audioBands`, `wep.bpm`,
  `wep.on('beat', …)`, `wep.on('audio', …)`), aperçu de l'interface. Réglages : *Paramètres › Audio*
  (activation, sensibilité, gain automatique, sensibilité du beat, attaque / relâchement, spectre en direct,
  vumètre graves / médiums / aigus avec pastille de beat et tempo).
- **Coût** : la capture ne tourne que si quelque chose est dessiné ; en pause ou en jeu plein écran, aucun
  thread audio.

## Tests

```powershell
cmake --build --preset vs2026-release --target WallEnginePaperTests
ctest --test-dir build/vs2026 -C Release
```

`tests/SpectrumAnalyzerTest.cpp` : sinusoïdes pures (100 Hz à 12 kHz) dans la bonne bande, silence nul,
retombée, niveau proportionnel au volume, gain automatique (source calme remontée, son fort intact, silence),
zones graves / médiums / aigus, relâchement réglable.
`tests/BeatDetectorTest.cpp` : clics à 90/120/128/140 BPM et kick + charleston à 100/120/128 BPM (tempo à ±2 BPM,
nombre de beats, charleston ignoré), décroissance de l'intensité, silence, bruit rose et son tenu sans beat, oubli
du tempo, sensibilité. `LWE_BEAT_TRACE=1` affiche la nouveauté et le seuil image par image.
`tests/ConfigTest.cpp` : aller-retour JSON des nouveaux réglages (dont écran de verrouillage et interface), ancien `config.json` (valeurs par défaut),
valeurs aberrantes bornées, transition aléatoire toujours concrète.
`tests/EffectsTest.cpp` : activité et animation des réglages d'effets, aller-retour JSON, ordre invalide remplacé,
ondulations (8 au plus, durée de vie) et traînée (espacement, 24 points, effacement).
`tests/ShaderSourceTest.cpp` : annotations `@param` / `@buffer` / `@channel` (feedback, résolution, image, audio,
clavier, erreurs signalées), messages du compilateur ramenés à la ligne du fichier, modèle « Nouveau shader ».
`tests/PackageTest.cpp` : chemins d'archive sûrs ou refusés, `project.json`, nom de dossier, aller-retour export →
import (shader + image de canal, réglages, effets), archives hostiles refusées sans rien écrire (zip-slip, chemin
absolu, bombe zip, taille, sans `project.json`, pas un zip), dossier racine unique accepté.
`tests/ControlTest.cpp` : lever / coucher du soleil (Paris été / hiver, New York, Sydney, Tromsø polaire),
plages horaires (passage de minuit, trou, fin exclue), modes soleil et thème, format et lecture des raccourcis,
correspondance d'exécutable, priorité des profils, réglages effectifs (profil, animations réduites).
`tests/I18nTest.cpp` : langue forcée ou automatique, repli sur le français, identifiants ImGui `##` conservés,
`TrFormat`, table anglaise cohérente (clés uniques, mêmes champs `{}`, retours à la ligne et `%` dans les deux
langues : une traduction ne peut pas provoquer d'erreur de formatage).
`tests/DepthMapTest.cpp` : carte associée (`_depth`, `.depth`, carte sans image = fond ordinaire), plage étirée
malgré un pixel aberrant, inversion, carte uniforme, dilatation du premier plan et adoucissement des marches, zoom de
couverture suffisant pour tout plan de mise au point, nombre de pas.

## Points d'architecture

**Accroche au bureau.** `DesktopHost` envoie `0x052C` à `Progman` puis détecte la disposition : *classique*
(WorkerW de premier niveau derrière les icônes) ou *24H2+* (WorkerW enfant de Progman : nos surfaces sont
insérées sous `SHELLDLL_DefView`, avec `WS_EX_LAYERED`). À la fermeture, le papier peint natif est repeint ; un
filtre d'exception fait de même en cas de plantage. Redémarrage de l'Explorateur et changements d'écrans gérés.

**Pauses.** Pause globale (manuelle, écran éteint, session verrouillée, batterie) et pause **par écran** :
toutes les 500 ms, `PerformanceWatchdog` repère une application plein écran ou borderless (ou maximisée, en
option) sur chaque écran ; seul l'écran recouvert cesse d'être dessiné. Quand plus rien n'est dessiné, le thread
dort (0 % CPU) et la mémoire temporaire du pilote est rendue (`IDXGIDevice3::Trim`).

**Coût.** Device créé avec `PREVENT_INTERNAL_THREADING_OPTIMIZATIONS`, swap chains flip avec objet d'attente de
latence, priorité CPU basse et priorité GPU abaissée, shaders compilés une seule fois pour N écrans.
Mesuré (RTX 3080, 2 écrans 1080p, 60 FPS) : ~2,3 % d'un cœur et ~47 Mo fenêtre fermée ; ~3 % et ~56 Mo
fenêtre ouverte.

**Repos.** Quand aucune surface n'a rien présenté depuis ~0,5 s (image fixe, vidéo entre deux trames lentes) et
que la souris ne bouge pas, la boucle ne se réveille plus que 10 fois par seconde au lieu de 60 : une image fixe
passe de ~1 à 3 % d'un cœur à ~0,3 à 0,9 %. Le moindre mouvement de souris (parallaxe), un réglage ou un
changement de fond rétablit aussitôt la cadence normale.

## Créer son fond

Quatre chemins, du plus simple au plus libre :

1. **Une image ou une vidéo** : *Bibliothèque › Importer…* (ou glisser-déposer le fichier sur la fenêtre). Le
   fichier est copié dans `%APPDATA%\WallEnginePaper\library` ; réglages (ajustement, parallaxe, couleur) et
   effets (bloom, pluie…) dans le panneau latéral.
2. **Un shader** : onglet *Éditeur › Nouveau*. Le modèle commenté est enregistré dans la bibliothèque et s'affiche
   dans l'aperçu à chaque frappe ; les erreurs sont surlignées à la ligne. Ajouter des réglages avec `@param`, du
   son avec `iBass` / `iBeat`, des passes avec `@buffer` (voir [Écrire un shader](#écrire-un-shader)), puis
   *Appliquer comme fond*. Un éditeur externe convient aussi : chaque sauvegarde recompile à chaud.
3. **Une page web** : un dossier avec `index.html` et `project.json` (titre, type `web`, aperçu, réglages),
   importé par *Importer…* (choisir le dossier ou le `project.json`). Tout est servi en local : pas de CDN,
   embarquer bibliothèques, polices et images dans le dossier. Exemples à copier : `assets/web/constellation`
   (Canvas 2D, réglages, souris), `assets/web/sphere` (WebGL2, son), `assets/web/nowplaying` (morceau en cours),
   `assets/web/widgets` (statistiques, thème).
4. **Le partager** : clic droit › *Exporter en paquet .wep…* ; le destinataire double-clique sur le fichier.

Champs de `project.json` : `title`, `type` (`shader`, `video`, `image`, `web`), `file` (fichier principal,
relatif au dossier), `preview` (image affichée dans la bibliothèque), `description`, `author`, `properties`.
Une propriété : `type` `slider` (`value`, `min`, `max`), `bool` ou `color` (`[r, g, b]` entre 0 et 1), `label`.

### API JavaScript des fonds web

Injectée avant le chargement de la page, en lecture seule : `const wep = window.wallEnginePaper;`

| Membre | Type | Contenu |
|---|---|---|
| `wep.mouse` | objet | `x`, `y` (pixels de la page), `nx`, `ny` (0–1), `inside` (curseur sur cet écran) |
| `wep.audio` | `Float32Array(64)` | spectre, 0–1, des graves aux aigus |
| `wep.audioLevel` | nombre | niveau global, 0–1 |
| `wep.audioBands` | objet | `bass`, `mid`, `treble`, 0–1, lissés |
| `wep.bpm` | nombre | tempo estimé (0 si inconnu) |
| `wep.beat` | nombre | 1 au beat, décroît jusqu'au suivant |
| `wep.params` | objet | valeurs des `properties` du `project.json` (nombre, booléen, `[r, g, b, a]`) |
| `wep.volume`, `wep.muted` | nombre, booléen | volume de l'application (appliqué aussi aux `<audio>` / `<video>` de la page) |
| `wep.paused` | booléen | fond en pause (plein écran, pause manuelle…) : arrêter les animations coûteuses |
| `wep.media` | objet | `available`, `title`, `artist`, `album`, `app`, `playing`, `position`, `duration` (s), `artwork` (data URL) |
| `wep.mediaPosition()` | fonction | position du morceau extrapolée depuis la dernière mise à jour (s) |
| `wep.system` | objet ou `null` | `cpu` (%), `ram {percent, used, total}` (Go), `gpu` (%), `vram {used, total}`, `battery {percent, charging}`, `time` |
| `wep.theme` | objet | `dark`, `accent` (`'#rrggbb'`), `accentRgb` (`[r, g, b]`) |
| `wep.on(type, fn)` | fonction | abonnement à un évènement (ci-dessous) |

| Évènement | Argument | Fréquence |
|---|---|---|
| `'params'` | `wep.params` | au chargement et à chaque réglage |
| `'mouse'` | `wep.mouse` | à chaque mouvement ou clic (aussi rejoués en `pointermove`, `mousedown`, `click`… sur la page) |
| `'audio'` | `wep.audio` | à chaque image quand le son est actif |
| `'beat'` | `{bpm, count, time}` (`time` : `performance.now()`) | à chaque beat |
| `'pause'` | booléen | à chaque pause / reprise |
| `'media'` | `wep.media` | une fois par seconde et au changement de morceau (pochette seulement au changement) |
| `'system'` | `wep.system` | une fois par seconde |
| `'theme'` | `wep.theme` | au chargement et au changement de thème ou d'accent |

`'media'` et `'system'` ne sont collectés que si la page s'y abonne. Exemple minimal :

```html
<canvas id="c"></canvas>
<script>
  const wep = window.wallEnginePaper, c = document.getElementById('c'), g = c.getContext('2d');
  let pulse = 0, color = [0.5, 0.4, 1];
  wep.on('params', p => { if (p.color) color = p.color; });
  wep.on('beat', () => { pulse = 1; });
  (function frame() {
    c.width = innerWidth; c.height = innerHeight;
    const r = 60 + 200 * wep.audioBands.bass + 80 * pulse;
    g.fillStyle = `rgb(${color.map(v => v * 255).join(',')})`;
    g.beginPath(); g.arc(c.width * wep.mouse.nx || c.width / 2, c.height / 2, r, 0, 7); g.fill();
    pulse *= 0.9;
    requestAnimationFrame(frame);
  })();
</script>
```

## Écrire un shader

```hlsl
// @title Mon fond
// @description Affichée dans la bibliothèque.
// @param float intensity 1.0 0.0 2.0 "Intensité"
// @param color baseColor 0.2 0.5 1.0 "Couleur"
// @param bool  showBars  true        "Afficher le spectre"

void mainImage(out float4 fragColor, in float2 fragCoord)
{
    float2 uv = fragCoord / iResolution.xy;          // origine en bas à gauche (Shadertoy)
    float3 col = baseColor.rgb * intensity * (0.5 + AudioBass());
    fragColor = float4(col, 1.0);
}
```

Uniformes : `iResolution`, `iTime`, `iTimeDelta`, `iFrame`, `iFrameRate`, `iDate`, `iMouse`, `iMouseNorm`,
`iParallax`, `iMouseInside`, `iAudioLevel`, `iAudioSpectrum[16]` (via `AudioBand(i)`, `AudioSample(x)`).

| Uniforme audio | Contenu |
|---|---|
| `iBass`, `iMid`, `iTreble` | zones ~20–250 Hz, 250 Hz–4 kHz, 4–16 kHz, lissées, [0, 1] (aussi `AudioBass()`…) |
| `iBeat` | 1 au beat, décroît jusqu'au suivant |
| `iBpm` | tempo estimé (0 si inconnu) |
| `iBeatTime` | secondes depuis le dernier beat |
| `iBeatCount` | nombre de beats depuis l'affichage du fond |

Chaque `@param` (16 max) devient une macro et un réglage dans l'interface. Alias GLSL fournis (`vec2/3/4`,
`fract`, `mix`, `mod`, `texture`, `texelFetch`…). Le dossier du shader est surveillé (`ReadDirectoryChangesW`) :
sauvegarder le fichier, un `#include` ou une image de canal, même depuis un autre éditeur, recompile à chaud ;
une erreur garde la version précédente et part dans le journal.

### Multi-passes et canaux

Jusqu'à quatre buffers (A à D, flottants 16 bits) rendus dans l'ordre avant l'image, avec feedback : une passe
qui lit son propre buffer, ou un buffer pas encore rendu, obtient l'image précédente (ping-pong).

```hlsl
// @buffer A half                      // passe mainBufferA, à mi-résolution (ou quarter, 0.1 à 1)
// @channel A 0 A                      // iChannel0 de A = A à l'image précédente (feedback)
// @channel A 1 audio                  // texture 64x2 : spectre (v = 0,25) et forme d'onde (v = 0,75)
// @channel image 0 A                  // l'image lit le buffer A de cette image
// @channel image 1 image bruit.png    // image (chemin relatif au shader), répétée ; « clamp » pour borner
// @channel image 2 keyboard           // 256x3 : enfoncée, appuyée à cette image, bascule

void mainBufferA(out float4 fragColor, in float2 fragCoord) { /* ... Channel0(uv) ... */ }
void mainImage(out float4 fragColor, in float2 fragCoord) { fragColor = Channel0(fragCoord / iResolution.xy); }
```

Lecture des canaux dans la convention Shadertoy (v = 0 en bas) : `Channel0(uv)` … `Channel3(uv)`,
`ChannelFetch(iChannel0, pixel)`, `iChannelResolution[n].xy`. Dans une passe de buffer, `iResolution` est la taille
du buffer et la sortie est brute (ni teinte ni luminosité). Le clavier n'est lu que lorsque le bureau lui-même a le
focus, et seulement pour quelques touches de jeu (flèches, ZQSD/WASD, espace, 1-5).

### Éditeur intégré

Onglet **Éditeur** (ou *Modifier dans l'éditeur* depuis la Bibliothèque) : coloration (mots-clés, types,
fonctions, uniformes, annotations), numéros de ligne, erreurs HLSL surlignées à la ligne avec leur message,
liste cliquable des erreurs, aperçu en direct recompilé 0,35 s après la dernière frappe (l'aperçu garde la
dernière version valide), Ctrl+S, *Appliquer comme fond*. Un fichier modifié dans un autre éditeur est rechargé,
ou signalé si le texte ouvert n'est pas enregistré. **Nouveau** part d'un modèle commenté (réglages, audio,
pistes pour le multi-passes) enregistré dans la bibliothèque de l'utilisateur.

### Pack de contenu

| Fond | Type | Particularités |
|---|---|---|
| Ondes de choc | shader, son | un anneau par beat, cœur sur les graves, cercle de spectre |
| Tunnel spectral | shader, son | parois = spectre, vitesse suivant le tempo |
| Coucher synthwave | shader, son | ville = spectre, grille qui s'illumine au beat |
| Nébuleuse pulsée | shader, son | étoiles sur les aigus, couleurs sur les médiums, cœur au beat |
| Réaction-diffusion | shader multi-passes | Gray-Scott sur deux buffers (2 pas par image), souris et beats ensemencent |
| Encre dans l'eau | shader multi-passes | encre transportée par un courant sans divergence, feedback |
| Océan au crépuscule | shader | houle analytique, scintillement du soleil, nuages |
| Géode | shader | cristaux de Voronoï en anneaux, facettes et éclats |
| Sphère audio | web (WebGL2) | 18 000 points, latitude = bande de fréquence |
| Orbites | web (Canvas) | planètes éclairées avec traînées, soleil au beat |

Coût mesuré (RTX 3080, 2 écrans 1080p à 60 FPS, `docs/bench-phase6.txt`) : de 2,5 % (synthwave) à 11 %
(nébuleuse) de GPU. Un écran 4K compte deux fois plus de pixels que ces deux écrans réunis : environ 5 à 22 %
de ce GPU, soit une marge confortable pour 60 FPS en 4K sur une carte trois fois moins puissante.

## Configuration

`%APPDATA%\WallEnginePaper\config.json` (reprise automatique de l'ancien `%APPDATA%\LocalWallpaperEngine`).
Fonds importés : `%APPDATA%\WallEnginePaper\library`. Journal : `%APPDATA%\WallEnginePaper\log.txt`.

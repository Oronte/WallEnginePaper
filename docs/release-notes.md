## WallEnginePaper 2.0

Moteur de fonds d'écran animés pour Windows 10/11, 100 % local : aucune requête réseau, aucun compte, aucune télémétrie.

### Nouveautés
- **Audio avancé** : graves/médiums/aigus, détection de battements et BPM, gain automatique ; uniforms `iBass`, `iMid`, `iTreble`, `iBeat`, `iBpm`… et API web `wep.audioBands`, `wep.bpm`, `wep.on('beat')`.
- **Transitions** entre fonds (fondu, glissement, zoom, dissolution…).
- **Automatisation** : raccourcis globaux, plages horaires, lever/coucher du soleil, thème Windows, profils, mouvement réduit.
- **Intégration système** : morceau en cours (SMTC), statistiques CPU/GPU/RAM, couleur d'accent pour les fonds web.
- **Post-effets** (bloom, aberration, grain, vignette, scanlines…), particules (neige, pluie, lucioles…) et interaction souris.
- **Éditeur de shader** intégré avec rechargement à chaud, multi-passes (buffers A–D, `iChannel0..3`), pack de 8 nouveaux shaders et 4 fonds web.
- **Paquets `.wep`** : export, import sécurisé, glisser-déposer, double-clic.
- **Interface FR/EN** (langue de Windows par défaut), sortie **HDR scRGB** optionnelle, DPI par écran.

### Fichiers
- `WallEnginePaper-x.y.z-setup.exe` : installateur par utilisateur (sans droits administrateur), lancement au démarrage optionnel, désinstallation propre.
- `WallEnginePaper-x.y.z-portable.zip` : version portable (exécutable + fonds fournis).
- `WallEnginePaper-x.y.z-symbols.zip` : symboles de débogage (`.pdb`).

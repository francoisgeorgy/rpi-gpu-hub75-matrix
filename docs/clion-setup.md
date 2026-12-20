# Configuration CLion pour le Pi 5 (`rpi5hub75`)

*English version: [clion-setup.en.md](clion-setup.en.md).*

Le projet s'édite sur le Mac et se compile, s'exécute et se débogue sur le
Pi 5 (`rpi5hub75`) via une toolchain SSH de CLion. Configuration validée le
2026-12-20 (CLion 2026.3).

Résumé :

| Élément | Valeur |
|---|---|
| Toolchain | `rpi5hub75`, SSH `francois@rpi5hub75:22` (clé `~/.ssh/id_rsa`) |
| Profils CMake | `Debug-rpi5hub75`, `Release-rpi5hub75` |
| Dossier local | `/Users/francois/dev/hub75/rpi-gpu-hub75-matrix` |
| Dossier sur le Pi | `/home/francois/dev/hub75/rpi-gpu-hub75-matrix` |
| Débogueur | profil `GDB` (gdb 16.3 du Pi) |
| Type de projet | CMake uniquement (pas Makefile) |

Les droits nécessaires pour exécuter en `francois` plutôt qu'en root sont
décrits dans [run-as-user.md](run-as-user.md).

## 1. Toolchain `rpi5hub75`

**Settings > Build, Execution, Deployment > Toolchains**

![Toolchain rpi5hub75](images/clion/toolchain-rpi5hub75.png)

- **Credentials** : `francois@rpi5hub75:22`, authentification par clé. Ne
  pas utiliser `root` (voir [run-as-user.md](run-as-user.md)).
- **CMake** : *Remote Host CMake* (3.31.6 sur le Pi).
- **Build Tool / compilateurs** : détectés sur le Pi (`gmake`, `cc` = GCC 14).
- **Debugger** : *Remote Host GDB* (16.3). Ce champ est déprécié au profit des
  *Debug Profiles* (section 5) ; l'avertissement jaune peut être ignoré.

Les outils MCP de CLion ne peuvent pas modifier une toolchain SSH : ces
réglages se font à la main.

## 2. Profils CMake

**Settings > Build, Execution, Deployment > CMake**

![Profil Debug-rpi5hub75](images/clion/cmake-profile-debug.png)

![Profil Release-rpi5hub75](images/clion/cmake-profile-release.png)

| Profil | Build type | Toolchain | Dossier de build | Bibliothèques |
|---|---|---|---|---|
| `Debug-rpi5hub75` | Debug | `rpi5hub75` | `cmake-build-debug-rpi5hub75` | `librpihub75_dbg.so`, `-O0 -g` |
| `Release-rpi5hub75` | Release | `rpi5hub75` | `cmake-build-release-rpi5hub75` | `librpihub75.so`, `-O3 -ffast-math` |

- Debug pour le débogueur, Release pour juger la fluidité de l'affichage.
- Options de brochage du HAT (si besoin) dans **CMake options** :
  `-DADA_HAT=1` ou `-DHZELLER=1`.
- Le profil local `Debug` (toolchain `Default`, macOS) a été supprimé : la
  configuration échoue sur Mac (pas de GLES/GBM/EGL).

## 3. Déploiement

**Settings > Build, Execution, Deployment > Deployment**, serveur
`rpi5hub75`, onglet **Mappings**

![Mappings du déploiement](images/clion/deployment-mappings.png)

- **Local path** : `/Users/francois/dev/hub75/rpi-gpu-hub75-matrix`
- **Deployment path** : `/home/francois/dev/hub75/rpi-gpu-hub75-matrix`
  (même arborescence que sur le Mac). Relatif au *Root path* de l'onglet
  *Connection*, qui vaut `/`.
- **Web path** : vide. L'avertissement « Web path is not specified » est
  sans importance (sert au développement web).
- **Excluded Paths** : garder `cmake-build-*`.

CLion copie les sources vers le Pi à chaque modification et au rechargement
CMake. Si un build semble compiler une ancienne version d'un fichier :
**Tools > Deployment > Upload to rpi5hub75**.

### Pièges rencontrés

- **Un dossier par projet** : chaque projet CLion doit se déployer dans son
  propre dossier sur le Pi. Un ancien projet du même nom
  (`~/dev/projects/led-panel/rpi-gpu-hub75-matrix`) se déployait dans
  `/home/francois/dev/rpi-gpu-hub75-matrix` en même temps que celui-ci :
  chacun écrasait les fichiers de l'autre et CMake compilait le mauvais
  `CMakeLists.txt`.
- **`/tmp/tmp.XXXX`** : le dossier proposé par défaut par CLion est dans
  `/tmp` (tmpfs, vidé au redémarrage) et appartient à l'utilisateur SSH du
  moment. Après un passage de `root` à `francois`, l'ancien dossier devient
  inaccessible : il faut changer le *Deployment path*.

## 4. Projet CMake uniquement

Le dépôt contient aussi un `Makefile`. Si CLion lie le projet à la fois à
CMake et au Makefile :

- il crée une cinquantaine de configurations « Native Application » (`all`,
  `install`, `test-*`...) liées à la toolchain `Default` ;
- le sélecteur de profil CMake de la barre du haut se bloque.

Correctif (CLion fermé, sinon il réécrit les fichiers) :

- `.idea/misc.xml` : retirer les composants `MakefileSettings` et
  `MakefileWorkspace` (garder `CMakeWorkspace`) ;
- `.idea/workspace.xml` : retirer `MakefileLocalSettings` et les
  configurations `CLionNativeAppRunConfigurationType`.

À la réouverture, refuser la proposition de charger le projet Makefile.

## 5. Profil de débogage

**Settings > Build, Execution, Deployment > Debugger > Debug Profiles**

![Debug Profiles](images/clion/debug-profiles.png)

- Profil **`GDB`**, type GDB, **Executable** vide (*Auto-detected GDB*) :
  avec la toolchain distante, CLion utilise le gdb du Pi (`/usr/bin/gdb`,
  16.3). En cas d'échec, mettre `/usr/bin/gdb` explicitement.
- **Available for all projects** coché : le profil est enregistré dans les
  réglages globaux de CLion
  (`~/Library/Application Support/JetBrains/CLion2026.3/options/mac/debug-profiles.xml`)
  et apparaît dans tous les projets. Décocher pour le limiter à ce projet.
- **LLDB** apparaît « Not compatible » : normal, la cible est Linux/ARM via
  gdb distant.

### `arm-none-eabi-gdb` : à ne pas utiliser ici

Ce profil pointait vers `/opt/homebrew/bin/arm-none-eabi-gdb`, le débogueur
du Mac pour les microcontrôleurs (Pico). Il ne sait pas déboguer un programme
Linux sur le Pi. Il était défini dans `.idea/debug-profiles.local.json`,
fichier propre à ce projet : le supprimer ici ne touche pas les projets Pico,
qui ont chacun leur propre profil dans leur `.idea` (par exemple
« Pico ARM GDB » dans `euroscope75-pico`).

## 6. Barre d'outils

![Sélection des profils](images/clion/toolbar-profiles.png)

Sélection attendue : **`Debug-rpi5hub75 | GDB`** (ou `Release-rpi5hub75`),
puis la configuration à lancer (`c_pixel_buffer`, `c_solid_color`,
`c_shader`, `c_video`, `example_runtime`).

Les entrées `rpihub75*` de la liste des configurations sont des
bibliothèques, pas des programmes : elles ne se lancent pas et peuvent être
supprimées de la liste.

## 7. Configurations de lancement

Dans **Run > Edit Configurations...**, pour chaque programme :

- **Program arguments** : la géométrie des panneaux, par exemple
  `-W 128 -H 64 --panel-width 64 --panel-height 64`. Ajouter `--offscreen`
  pour tester sans GPIO.
- **Working directory** : `$ProjectFileDir$`. `c_shader`, `c_video` et
  `example_runtime` ouvrent `assets/...` et `shaders/...` en chemin relatif.
  Le dossier de build convient aussi (liens symboliques créés par CMake).
- **Run with root privileges** : décoché.

### `taskset`

En mode GPIO, les programmes doivent être lancés avec `taskset -c 0-2`
(voir [taskset-cpu3.md](taskset-cpu3.md)). Pour l'inclure dans une
configuration :

- **Target** : la cible (pour que CLion compile avant de lancer) ;
- **Executable** : `/usr/bin/taskset` ;
- **Program arguments** : `-c 0-2 <binaire> <options>`, par exemple
  `-c 0-2 /home/francois/dev/hub75/rpi-gpu-hub75-matrix/cmake-build-release-rpi5hub75/c_solid_color --color red`.

Avec ce montage, le débogueur s'attache à `taskset` et non au programme :
pour déboguer, lancer la cible directement.

## 8. Vérifier le débogueur

1. Profil `Debug-rpi5hub75 | GDB`, configuration `c_solid_color`, arguments
   `--offscreen --color red`.
2. Point d'arrêt dans `parse_color()` (`examples/c_solid_color.c`).
3. **Debug** : l'exécution doit s'arrêter et afficher les variables.

En mode GPIO, une pause du débogueur arrête aussi le balayage des panneaux :
l'image se fige, souvent sur une seule ligne très lumineuse. Préférer
`--offscreen` ou des points d'arrêt brefs.

## 9. État du Pi

Nettoyé le 2026-12-20 : il ne reste de ce projet que
`/home/francois/dev/hub75/rpi-gpu-hub75-matrix`. Supprimés :

- les anciens dossiers de déploiement CLion (`/tmp/tmp.*`,
  `/home/francois/dev/rpi-gpu-hub75-matrix`, `/root/tmp/*` du projet
  `euroscope75-pi`) ;
- le clone `~/rpi-gpu-hub75-matrix.origin` (upstream `877d90c`, nov. 2025) ;
- l'ancienne installation `sudo make install` :
  `/usr/local/lib/librpihub75*.so` et `/usr/local/include/rpihub75/`.

Les programmes compilés par CMake n'ont besoin d'aucune installation
système : ils chargent les bibliothèques de leur dossier de build (rpath).

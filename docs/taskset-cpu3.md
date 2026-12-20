# Pourquoi `taskset -c 0-2` ?

*English version: [taskset-cpu3.en.md](taskset-cpu3.en.md).*

Les exemples se lancent avec `taskset -c 0-2` pour réserver le cœur 3 du Pi 5
au thread qui pilote les GPIO des panneaux.

## Pourquoi un cœur dédié

Un panneau HUB75 n'a pas de mémoire d'image. Le Pi doit balayer les lignes en
continu (bits RGB, horloge, latch), des milliers de fois par seconde, avec un
timing régulier. Si ce thread est interrompu, même brièvement (ordonnanceur,
interruption, autre thread sur le même cœur), une ligne reste allumée trop
longtemps ou trop peu : scintillement, lignes plus claires, couleurs instables.

## Comment le projet s'organise

- Le thread de balayage GPIO s'attache lui-même au cœur 3. C'est imposé dans
  le code natif (`include/gpio_affinity.h`, détails dans
  `docs/design/GPIO_CPU3_PLAN.md`). Si le cœur 3 n'est pas disponible, le
  démarrage GPIO échoue volontairement plutôt que de balayer depuis un autre
  cœur.
- Les autres threads (rendu GPU, décodage vidéo FFmpeg, conversion des pixels)
  ne fixent pas leur affinité : ils héritent de celle du processus.
- `taskset -c 0-2` lance donc le processus sur les cœurs 0 à 2. Tous les
  threads de travail y restent, sauf le thread de balayage, qui s'étend
  explicitement au cœur 3.

Sans `taskset`, le décodage vidéo ou le rendu peut tourner sur le cœur 3 et
perturber le balayage.

## Complément système : `bin/isolate_cpu3.sh`

`taskset` ne règle que le placement des threads du programme lancé. Le script
`bin/isolate_cpu3.sh` isole le cœur 3 au niveau du système :

- systemd place tous les services sur les cœurs 0 à 2 ;
- les interruptions matérielles sont déplacées hors du cœur 3 ;
- le Bluetooth est désactivé.

Le README et le plan de conception supposent cette isolation déjà en place.
Ce script modifie la configuration système du Pi : le lire avant de le lancer.

## Dans CLion

Une configuration *CMake Application* peut passer par `taskset` :

- **Target** : la cible à compiler (ex. `c_shader`), pour que CLion compile
  avant de lancer.
- **Executable** : `/usr/bin/taskset`.
- **Program arguments** : `-c 0-2 <chemin du binaire sur le Pi> <options>`,
  par exemple
  `-c 0-2 /home/francois/dev/hub75/rpi-gpu-hub75-matrix/cmake-build-release-rpi5hub75/c_shader -W 64 -H 64`.

Le dossier du Pi est le *Deployment path* de CLion (voir
[clion-setup.md](clion-setup.md)).

Limite : avec ce montage, le débogueur s'attache à `taskset`, pas au
programme. Pour déboguer, lancer la cible directement sans `taskset`, ou avec
`--offscreen`.

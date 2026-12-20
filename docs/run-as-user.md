# Lancer les programmes sans root

*English version: [run-as-user.en.md](run-as-user.en.md).*

Les programmes basés sur `h75_runtime` (`c_*`, `example_runtime`) n'ont pas
besoin de root. Un utilisateur normal obtient les mêmes performances que root
à condition :

1. d'appartenir aux bons groupes (accès aux périphériques) ;
2. d'avoir les droits temps réel (`rtprio`, `memlock`).

Configuration appliquée sur `rpi5hub75` le 2026-12-20 pour l'utilisateur
`francois`.

## 1. Accès aux périphériques : groupes

| Périphérique | Usage | Groupe |
|---|---|---|
| `/dev/gpiomem0` | GPIO du Pi 5 (`src/runtime.c`) | `gpio` |
| `/dev/pio0` | option `--pio-oe` (`src/pio_oe.c`) | `gpio` |
| `/dev/dri/renderD128` | GPU : shaders, vidéo | `render` |
| `/dev/dri/card0` | GPU, accès de secours | `video` |

`francois` était déjà dans ces trois groupes. Pour un autre utilisateur :

```bash
sudo usermod -aG gpio,render,video "$USER"   # puis se reconnecter
```

## 2. Droits temps réel : `/etc/security/limits.d/90-hub75.conf`

Au démarrage, le thread de balayage (`src/gpio_rt.c`) demande :

- `SCHED_FIFO` priorité 80 (`H75_GPIO_RT_DEFAULT_PRIO`) : pas
  d'interruption par les tâches du noyau sur le cœur 3 ;
- `mlockall()` : pas de défaut de page pendant le balayage.

Sans droits, les deux échouent sans bloquer le programme, mais l'affichage
peut avoir des à-coups. Les messages sur stderr le signalent :

```
[hub75] notice: SCHED_FIFO(80) unavailable (...)
[hub75] notice: mlockall() unavailable (...)
```

Fichier créé (root, mode 644) :

```
# HUB75 GPU matrix: real-time scanner without root (rpi-gpu-hub75-matrix).
# SCHED_FIFO (the scanner uses priority 80) and mlockall() for user francois.
# Applied by pam_limits at login (SSH, console). Re-login to take effect.
francois  -  rtprio   99
francois  -  memlock  unlimited
```

Il est appliqué par `pam_limits` à l'ouverture de session (SSH et console,
voir `/etc/pam.d/sshd` et `/etc/pam.d/login`). Il faut donc se reconnecter.

Vérifier :

```bash
ulimit -r   # 99        (avant : 0)
ulimit -l   # unlimited (avant : 8192)
```

Annuler : `sudo rm /etc/security/limits.d/90-hub75.conf`, puis se reconnecter.

### Service systemd

`pam_limits` ne s'applique pas aux services systemd. Pour un service lancé
sous `francois`, mettre les limites dans l'unité :

```ini
[Service]
User=francois
LimitRTPRIO=99
LimitMEMLOCK=infinity
ExecStart=/usr/bin/taskset -c 0-2 /chemin/vers/programme ...
```

## 3. Vérification

Test fait en `francois`, en mode GPIO :

```
$ taskset -c 0-2 ./c_solid_color --color navy -b 30 --seconds 2
[hub75] notice: SCHED_FIFO(80) active with RT throttling (950000/1000000 us); ...
Display: 64x64 | gpio | brightness=30/254 | color=0,0,128 (0x000080)
```

`SCHED_FIFO(80)` est actif et aucun message `mlockall() unavailable` : la
configuration fonctionne. Le message restant concerne le bridage temps réel
(section 5), qui touche aussi root.

## 4. Ce que root apporte encore

Seulement l'ancienne API (`hub75_display_run` dans `src/rpihub75.c`), quand
la variable d'environnement `HUB75_LEGACY_RT` est définie :

- passage du gouverneur CPU en `performance` ;
- `sched_rt_runtime_us = -1` (désactive le bridage temps réel) ;
- `SCHED_DEADLINE`, qui exige `CAP_SYS_NICE` (la limite `rtprio` ne suffit
  pas).

Les programmes `c_*` et `example_runtime` n'utilisent pas ce chemin.

Alternative à `limits.d` : `sudo setcap cap_sys_nice,cap_ipc_lock+ep <binaire>`.
Moins pratique : à refaire après chaque compilation, et en mode sécurisé glibc
ignore `LD_LIBRARY_PATH` et les rpath `$ORIGIN`, ce qui peut empêcher le
chargement de `librpihub75*.so`.

## 5. Réglages système (non modifiés)

Ces réglages valent pour root comme pour `francois`. Ni l'API runtime ni
`configure-system.py` ne les changent.

- **Bridage temps réel** : `/proc/sys/kernel/sched_rt_runtime_us` vaut
  `950000`. Le noyau suspend les tâches temps réel ~50 ms par seconde. La
  bibliothèque l'affiche et recommande une pause entre cycles :
  `example_runtime --frame-pause-us N` (les programmes `c_*` n'ont pas cette
  option). Autre solution : relever la valeur via `/etc/sysctl.d/`.
- **Gouverneur du cœur 3** : `ondemand`, donc la fréquence peut varier. Se
  fixe au démarrage (service systemd, `cpufrequtils`, etc.).

État actuel du Pi : `isolcpus=3` et `nohz_full=3` sont déjà dans
`/proc/cmdline`.

## 6. CLion

La toolchain `rpi5hub75` se connecte en `francois` et déploie dans
`/home/francois/dev/hub75/rpi-gpu-hub75-matrix`. Détails, captures d'écran
et pièges rencontrés lors du passage de `root` à `francois` :
[clion-setup.md](clion-setup.md).

Les droits temps réel s'appliquent aussi aux programmes lancés par CLion,
car il passe par une session SSH (donc par `pam_limits`).

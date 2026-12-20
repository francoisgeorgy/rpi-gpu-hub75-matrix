# Mode GPIO ou `--offscreen` ?

*English version: [gpio-vs-offscreen.en.md](gpio-vs-offscreen.en.md).*

```
taskset -c 0-2 example_runtime [OPTIONS]      (Pi 5 GPIO output, default)
example_runtime --offscreen [OPTIONS]         (render offscreen, no GPIO)
```

Ce ne sont pas deux façons de faire la même chose : seul le mode GPIO allume
les panneaux.

## Usage

- **Mode GPIO** (`taskset -c 0-2 ...`, par défaut) : utilisation réelle. C'est
  le mode recommandé dès que les panneaux sont branchés. Voir
  [taskset-cpu3.md](taskset-cpu3.md) pour le rôle de `taskset`.
- **`--offscreen`** : calcule les images sans rien envoyer aux panneaux. Sert
  au développement : tester un shader ou du texte sans panneaux, générer un
  aperçu avec `--dump-png`, lancer les tests, vérifier qu'un programme démarre
  sans risquer de toucher aux GPIO.

## Performances

L'offscreen affiche un FPS plus élevé, mais ce chiffre ne dit rien des
performances sur les panneaux. Dans `src/runtime.c`, le mode offscreen saute
une grande partie du travail :

- **Pas de thread de balayage GPIO** : `gpio_main` n'est pas lancé et
  `physical_open` n'est pas appelé.
- **Pas de conversion des images pour les panneaux** : le thread consommateur
  copie seulement l'image (`memcpy` dans `r->latest`), sans l'encodage BCM ni
  le mapping vers les lignes et les plans de bits.
- **Rendu GPU différent** : le format 10 bits `rgb10a2` n'est utilisé que hors
  offscreen.

Le Makefile le confirme (cible `bench-weighted-spatial`) : « Measures the real
encoder, unlike offscreen runtime FPS (which skips mapping) ». Et
`examples/README-runtime.md` : « Offscreen tests do not validate physical
output ».

## En pratique

1. Développer un shader ou une animation en `--offscreen` avec `--dump-png` :
   rapide et sans risque.
2. Juger la fluidité et le rendu réel en mode GPIO avec `taskset -c 0-2`, en
   profil Release.
3. Mesurer seulement le coût de l'encodage avec `make bench-weighted-spatial`
   (pas d'équivalent dans le `CMakeLists.txt`).

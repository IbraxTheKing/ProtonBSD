# ProtonBSD

Couche de compatibilité pour exécuter des jeux Windows sur FreeBSD amd64, construite autour de
Wine, DXVK et VKD3D-Proton.

**État : Phase 1, fondations (0.1.0).** ProtonBSD sait enregistrer et configurer des jeux,
détecter le matériel et diagnostiquer le système. Il ne lance encore aucun jeu : le premier moteur
d'exécution, WineBSD, arrive en Phase 2. Voir la [feuille de route](Documentation/roadmap.md).

## Compiler

Il faut un compilateur C++20 et CMake 3.22 ou plus récent.

```sh
# FreeBSD
pkg install cmake ninja nlohmann-json tomlplusplus doctest python3
# Debian, Ubuntu : pour développer tout ce qui ne dépend pas de FreeBSD
apt install cmake g++ nlohmann-json3-dev libtomlplusplus-dev doctest-dev python3

make            # compile dans out/
make test       # compile et lance les tests
make install    # installe dans /usr/local (à lancer en root)
```

`make core` et `make cli` compilent une partie seulement. On peut aussi appeler CMake directement.

## Utiliser

```sh
protonbsd diagnose                          # matériel détecté et points à corriger
protonbsd add demo --exe ~/jeux/demo.exe    # enregistre un programme Windows
protonbsd configure demo --env DXVK_HUD=fps # change ses réglages
protonbsd run demo                          # répond « no execution backend » pour l'instant
protonbsd logs demo                         # journal structuré du dernier lancement
protonbsd help
```

Les réglages s'appliquent du plus général au plus précis : machine
(`/usr/local/etc/protonbsd/config.toml`), utilisateur (`~/.config/protonbsd/config.toml`), jeu
(`~/.config/protonbsd/games/<id>.toml`), puis ligne de commande.

```toml
schema = 1

[settings]
backend = "winebsd"

[settings.environment]
DXVK_HUD = "fps"
```

`protonbsd configure` réécrit le fichier du jeu : les commentaires ajoutés à la main y sont perdus.

## Documentation

- [Architecture et règles de modularité](Documentation/architecture.md)
- [Feuille de route](Documentation/roadmap.md)
- [Dépendances et licences](Documentation/dependencies.md)

## Licence

[Apache-2.0](LICENSE) pour le code de ce dépôt. Les composants tiers gardent leur propre licence.

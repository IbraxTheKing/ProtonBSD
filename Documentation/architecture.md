# Architecture

## Couches

| Dossier | Rôle | Peut dépendre de |
|---|---|---|
| `Core` | Modèles, contrats, configuration, événements, modules | rien d'autre |
| `Application` | Gestion des jeux, choix du moteur, lancement | `Core` |
| `Platform` | Fichiers, détection du matériel | `Core` |
| `Backends` (Phase 2) | Moteurs d'exécution | `Core`, `Platform` |
| `Tools/Diagnostics` | Rapport de diagnostic | `Core`, `Application` |
| `Tools/CLI` | Ligne de commande ; assemble toutes les couches | tout |

Le test `architecture` (`Tests/Architecture/check_layers.py`) lit les `#include` et refuse toute
dépendance absente de ce tableau. Il vérifie aussi que le code propre à FreeBSD reste dans
`Platform/FreeBSD`, et que le Core ne nomme ni Steam, ni Wine, ni Linuxulator.

Un dossier n'apparaît dans le dépôt que lorsqu'il contient du code.

## Ajouter un moteur d'exécution

1. Implémenter `IExecutionBackend` (`Core/Contracts/IExecutionBackend.hpp`) dans `Backends/<Nom>`.
   L'ordre des appels et leurs obligations sont décrits dans ce fichier.
2. Installer son manifeste dans `share/protonbsd/modules/<id>.json`.
3. L'enregistrer dans `Tools/CLI/main.cpp` avec `registerBackend(id, priorité, fabrique)`.

Le Core et l'Application ne changent pas. Si l'utilisateur demande un moteur précis et qu'il est
inutilisable, le lancement échoue avec la raison : ProtonBSD ne le remplace jamais en silence.
Sans demande, le moteur utilisable de plus haute priorité est choisi.

Par rapport au contrat conceptuel de la spécification, les `bool` sont devenus des `Status` et
`Result<T>` qui portent un message d'erreur, et les méthodes reçoivent un `LaunchContext` (jeu,
préfixe, arguments, environnement déjà fusionnés) au lieu du seul jeu.

## Modules

Un manifeste déclare ce qu'est un module :

```json
{
  "id": "winebsd",
  "version": "1.0.0",
  "type": "execution-backend",
  "platform": ["freebsd-amd64"],
  "implements": ["IExecutionBackend"],
  "provides": ["win64"],
  "dependencies": { "protonbsd-core": ">=0.1.0" },
  "optional": true
}
```

Avant activation, ProtonBSD vérifie la plateforme, le type, les interfaces, les versions des
dépendances et l'absence de cycle. `protonbsd diagnose` affiche les modules refusés et pourquoi.

Un manifeste est ignoré si c'est un lien symbolique, ou si quelqu'un d'autre que root ou
l'utilisateur courant a pu l'écrire. **Aucun code tiers n'est chargé** : seuls les moteurs compilés
avec ProtonBSD peuvent s'exécuter. Charger des modules externes demandera d'abord de les isoler.

## Détection du matériel

Tout se lit sans privilège root :

| Information | Source |
|---|---|
| Système, processeur, mémoire | `sysctl` |
| Cartes graphiques | `/dev/pci`, puis `dev.nvidia.*` et `dev.drmn.*` pour le pilote attaché |
| Audio | `/dev/sndstat` |
| Clavier, souris, manettes | `kern.evdev.input.*` |
| Vulkan | présence du chargeur et des manifestes de pilotes |
| Linuxulator | `compat.linux.osrelease` |

Pour Vulkan, seuls les fichiers installés sont vérifiés. Interroger la carte (extensions, descriptor
indexing) relève de la Phase 3.

## Choix techniques

- **C++20 partout, pas encore de Rust.** Une CLI en Rust aurait demandé une interface C devant le
  Core, sans bénéfice à ce stade. Cargo entrera avec le gestionnaire de composants
  (téléchargement, signatures, retour arrière), où la spécification recommande Rust.
- **Dossier de compilation `out/`**, car `build/` entrerait en conflit avec `Build/` sur un système
  de fichiers insensible à la casse.
- **Versions** : `Build/components.json` est la seule source, pour CMake, la CLI et l'installation.
- **Écritures atomiques et fichiers privés** pour la configuration et les journaux. Les valeurs des
  variables d'environnement ne sont pas écrites dans les journaux.

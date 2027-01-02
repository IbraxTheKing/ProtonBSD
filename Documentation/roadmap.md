# Feuille de route

## Phase 1 : Fondations

- [x] Dépôt, architecture Core et contrats
- [x] Système de modules
- [x] Build system
- [x] CLI
- [x] Détection du matériel
- [x] Tests automatisés de base, sur Linux et FreeBSD

Les commandes `install` et `update` existent mais répondent qu'elles ne sont pas disponibles : elles
ont besoin du gestionnaire de composants.

## Phase 2 : WineBSD

Le port `emulators/wine-proton` de FreeBSD suit déjà Proton 11.0 et sait utiliser ntsync. Partir de
ce paquet évite de maintenir une compilation de Wine ; une compilation propre à ProtonBSD ne se
justifie que si un correctif nécessaire n'y est pas accepté.

- [x] Moteur `winebsd` au-dessus du Wine installé
- [x] Création, mise à jour et verrouillage des préfixes
- [x] Gestion des processus et arrêt propre
- [x] Lancement d'applications Windows simples, 64 et 32 bits
- [x] Audio, clavier et souris, testés avec une carte son factice et un écran virtuel

## Phase 3 : Graphismes

- [ ] Interrogation de Vulkan : cartes, extensions, descriptor indexing
- [ ] Essais Vulkan indépendants sur RTX 5070
- [ ] DXVK, puis VKD3D-Proton
- [ ] Mesures de performance

## Phase 4 : Hybrid

- [ ] Réutilisation de Linuxulator Steam Utils
- [ ] Gestion des runtimes et comparaison des moteurs

## Phase 5 : Steam

- [ ] Outil de compatibilité Steam, arguments, préfixes, mises à jour

## Phase 6 : Stabilisation

- [ ] Compatibilité, non-régression, documentation utilisateur, paquet FreeBSD

## Fonctions Linux : ce que FreeBSD fournit déjà

Constaté dans le système de base de FreeBSD 15.2 :

| Fonction | FreeBSD 15.2 |
|---|---|
| ntsync | natif, `ntsync(4)`, interface reprise du pilote Linux |
| eventfd | natif, `<sys/eventfd.h>` |
| timerfd | natif, `<sys/timerfd.h>` |
| memfd | natif, `memfd_create` |
| epoll | absent ; `kqueue` |
| io_uring, seccomp, cgroups, namespaces | absents ; Capsicum, `rctl` et jails couvrent une partie des besoins |

La présence d'une fonction ne garantit pas un comportement identique à celui de Linux.

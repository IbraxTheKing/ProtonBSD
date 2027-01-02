# Dépendances et licences

Le code de ce dépôt est sous Apache-2.0. Cette licence ne s'étend pas aux composants ci-dessous.

## Utilisées pour compiler

Bibliothèques d'en-têtes prises dans les paquets du système ; aucune copie dans ce dépôt. Leur code
est compilé dans l'exécutable `protonbsd` : un paquet binaire doit inclure leurs avis de copyright.

| Composant | Usage | Licence | Dans le binaire |
|---|---|---|---|
| toml++ | Configuration | MIT | oui |
| JSON for Modern C++ (nlohmann) | Manifestes, journaux, sorties JSON | MIT | oui |
| doctest | Tests | MIT | non |

## Prévues

Rien de ceci n'est encore redistribué. À revoir composant par composant avant toute distribution.

| Composant | Phase | Licence | Obligation principale |
|---|---|---|---|
| Wine | 2 | LGPL-2.1 ou ultérieure | Fournir les sources et les modifications |
| DXVK | 3 | zlib | Signaler les versions modifiées |
| VKD3D-Proton | 3 | LGPL-2.1 ou ultérieure | Fournir les sources et les modifications |
| Proton | 4 | plusieurs, selon le composant | À inventorier |
| Steam | 5 | propriétaire | Ne pas redistribuer |

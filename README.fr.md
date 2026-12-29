<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.4.4/banner.svg" width="100%" alt="Dolphin Design 2.4.4 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Quatre thèmes pour Dolphin, le gestionnaire de fichiers de KDE.</strong><br>
  Parcourez vos disques dans Ce PC, organisez vos onglets et prévisualisez vos fichiers sans quitter le dossier ouvert.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.4.4"><strong>Télécharger la V2.4.4</strong></a> &nbsp;·&nbsp;
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#sélectionner-des-fichiers">Sélection</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#compilation">Compilation</a> &nbsp;·&nbsp;
  <a href="#retour-au-mode-natif">Mode natif</a>
</p>

![Explorateur 11 affiche les volumes internes, les partages réseau et un lecteur USB dans Ce PC](docs/2.4.4/explorer-fr.png)

<p align="center"><sub>Explorateur 11 · Ce PC · Toutes les captures utilisent des dossiers d’exemple et des lecteurs simulés.</sub></p>

## Nouveautés de la V2.4.4

**Commencez une sélection à côté de n’importe quel dossier.** En vue Détails, la marge à gauche des icônes fonctionne désormais même quand le dossier contient des sous-dossiers. Faites glisser la souris vers le haut ou le bas pour sélectionner des lignes. Un clic dans cette marge laisse le dossier fermé. [Voir le geste](#sélectionner-des-fichiers).

| Depuis la V2.3 | À essayer |
| --- | --- |
| **Barre latérale** | Faites glisser le titre d’une section pour la déplacer. Cliquez dessus pour la replier. Tirez la bordure vers le bord de la fenêtre pour ne garder que les icônes, puis en sens inverse pour retrouver les noms. |
| **Ce PC** | Survolez un lecteur pour le repérer dans les deux volets. Les jauges s’animent à l’ouverture. Les capacités et les tailles de fichiers utilisent les unités décimales, avec 1 To pour 1 000 Go. |
| **Animations** | Choisissez la vitesse des transitions dans les onglets, les menus, la recherche et les aperçus. Si vous désactivez les animations dans KDE, Dolphin Design respecte ce choix. |
| **Commandes** | Retrouvez **Ouvrir KDE Connect** dans **⋯ → Outils** quand la commande est disponible. La barre d’adresse garde toute sa largeur. Le clic droit sur un fichier ne répète plus le menu principal. |

## Premiers pas

| Téléchargement | Quelle archive choisir ? |
| --- | --- |
| [**Kit Linux x86_64**](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/dolphin-design-v2.4.4-linux-x86_64.tar.gz) | Compilé et testé sous **Fedora Kinoite 45** avec **Dolphin natif 26.12.0**. Nécessite Python 3.11 ou supérieur et les composants KDE. |
| [**Code source**](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/dolphin-design-v2.4.4-source.tar.gz) | Pour un autre environnement Linux natif, [compilez le projet](#compilation) avec ses bibliothèques Qt et KDE. Les versions Flatpak et Snap ne sont pas prises en charge. |

### Essayer avant installation

Téléchargez le kit Linux et [SHA256SUMS](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/SHA256SUMS) dans le même dossier. Ouvrez un terminal à cet emplacement et vérifiez que la commande indique `OK` pour le kit.

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

```bash
tar -xzf dolphin-design-v2.4.4-linux-x86_64.tar.gz
cd dolphin-design-2.4.4
python3 preview.py --explorer
```

La démonstration ouvre **Ce PC** et **Documents** dans le thème Explorateur 11. Pour essayer Graphite, le thème par défaut, lancez `python3 preview.py`. Dans l’onglet du dossier personnel, sélectionnez `Bienvenue.txt` et appuyez sur <kbd>Espace</kbd> pour afficher l’aperçu rapide.

> [!WARNING]
> Le profil temporaire utilise les droits de votre compte et affiche vos **vrais lecteurs**. Les modifications effectuées ailleurs touchent vos fichiers réels. Ne placez aucun fichier personnel dans le dossier de démonstration. En général, il est supprimé à la fermeture. Même si la démonstration le conserve, il peut disparaître au redémarrage.

### Installer ou mettre à jour

Fermez toutes les fenêtres de Dolphin. Depuis le kit extrait ou le projet compilé, lancez ces commandes **avec votre compte habituel, sans sudo**.

```bash
python3 installer.py install
python3 installer.py check
```

Rouvrez Dolphin depuis le menu des applications KDE. L’installation ajoute un lanceur et un raccourci pour votre compte, applique la palette et les icônes, puis complète les réglages visuels manquants. Elle respecte le dossier de départ, la restauration des onglets et la confirmation de fermeture.

## Sélectionner des fichiers

Passez en vue **Détails** avec <kbd>Ctrl</kbd> + <kbd>3</kbd>. Sur la capture, le rectangle reste entièrement dans la marge. Il traverse cinq dossiers et un fichier.

![Vue Détails avec six lignes sélectionnées depuis la marge et la barre d’actions en bas](docs/2.4.4/details-fr.png)

- **Pour sélectionner**, faites glisser la souris dans la marge ou dans l’espace après les noms, même sur une ligne déjà sélectionnée. Les flèches <kbd>→</kbd> et <kbd>←</kbd> permettent toujours de déplier et replier les dossiers lorsque cette fonction est activée.
- **Pour déplacer un élément**, saisissez son icône ou son nom. Dès que vous sélectionnez plusieurs éléments, la barre du bas permet de les copier, de les mettre à la corbeille ou de vider la sélection.

## Thèmes

Ouvrez **Affichage → Thème**. Explorateur 11 conserve les onglets, la barre d’adresse, la recherche et les commandes au même endroit entre **Ce PC** et les dossiers. Pour retrouver cette disposition dans les autres thèmes, activez **Affichage → Configurer Dolphin Design… → Même barre dans Ce PC et les dossiers**.

| Graphite · Par défaut | Ardoise · Gris bleuté | Porcelaine · Clair |
| :---: | :---: | :---: |
| [![Dossiers colorés dans Graphite](docs/2.4.4/graphite-fr.png)](docs/2.4.4/graphite-fr.png) | [![Les mêmes dossiers dans Ardoise](docs/2.4.4/slate-fr.png)](docs/2.4.4/slate-fr.png) | [![Les mêmes dossiers dans Porcelaine](docs/2.4.4/porcelain-fr.png)](docs/2.4.4/porcelain-fr.png) |

Dans **Configurer Dolphin Design…**, ajustez la densité de la barre d’outils, la hauteur des lignes et la couleur d’accentuation. Choisissez des animations **Rapides**, **Équilibrées** (par défaut), **Fluides** ou au **Ralenti ×3**. Décochez **Animations de l’interface** pour les couper. Les profils JSON de la V2.3 restent compatibles. Vérifiez les réglages avant de valider, puis relancez Dolphin pour appliquer tous les changements.

## Raccourcis et gestes utiles

| Action | Comment faire |
| --- | --- |
| Réorganiser la barre latérale | Maintenez le bouton gauche sur un titre pour soulever la section. Relâchez à la position voulue ou appuyez sur <kbd>Échap</kbd> pour annuler. Au clavier, placez le focus sur le titre, puis utilisez <kbd>Maj</kbd> + <kbd>↑</kbd> ou <kbd>↓</kbd>. |
| Filtrer les lecteurs | Dans **Ce PC**, <kbd>Ctrl</kbd> + <kbd>F</kbd> recherche aussi dans les groupes repliés. Effacez le filtre pour rétablir leur disposition. |
| Examiner une partition | Dépliez **Volumes non montés**. Cliquez sur un volume pour consulter ses informations. Seul le bouton **Monter** demande le montage. |
| Consulter un fichier local | <kbd>Espace</kbd> ouvre l’aperçu des images, PDF et des 256 premiers Kio des fichiers texte UTF-8 ou JSON. <kbd>Échap</kbd> le ferme. <kbd>F11</kbd> affiche ou masque le panneau d’aperçu séparé. |
| Comparer deux dossiers | <kbd>F3</kbd> bascule en vue scindée. Si vous ouvrez **Ce PC** depuis cette vue, les deux dossiers restent dans l’onglet précédent. |
| Changer la présentation des lecteurs | Dans **Ce PC**, utilisez <kbd>Ctrl</kbd> + <kbd>1</kbd> pour la grille ou <kbd>Ctrl</kbd> + <kbd>3</kbd> pour la liste. Le tri des lecteurs est indépendant de celui des dossiers. |
| Organiser les onglets | Faites un clic droit sur un onglet pour l’épingler, créer un groupe ou réorganiser les groupes. Les commandes de fermeture groupée du design préservent les onglets épinglés. |
| Colorer un dossier | Sélectionnez un dossier local et ouvrez **Affichage → Couleur du dossier**. Vérifiez la cible indiquée en haut du menu. Pour annuler, choisissez **Rétablir l’icône du dossier**. |
| Affiner une recherche | Filtrez par type, date et taille. Un clic droit sur la sélection permet de copier les chemins, de renommer les fichiers ou de les mettre à la corbeille. Revérifiez la sélection si les résultats changent. |

## Compilation

Depuis la racine du [projet extrait](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/dolphin-design-v2.4.4-source.tar.gz) ou du dépôt Git, exécutez ces commandes dans un environnement correspondant au bureau cible.

```bash
./build.sh
python3 preview.py
```

Le script compile les deux modules, exécute CTest et prépare le kit dans `resources/`. Vous pouvez ensuite [installer le design](#installer-ou-mettre-à-jour).

<details>
<summary><strong>Dépendances, exemples de paquets et tests</strong></summary>

- Dolphin natif sous Linux, Bash, Python 3.11 ou supérieur, CMake 3.20 ou supérieur, Make ou équivalent et compilateurs C11 et C++20.
- Fichiers de développement de Qt 6.8 ou supérieur pour Core, Gui, Widgets, Xml, Pdf et PdfWidgets. Bibliothèques de développement KIO et Solid de KDE Frameworks 6.
- Modules KIO de recherche de fichiers et WebDAV pour les tests, dont le paquet KIO Extras de votre distribution. Le lanceur et l’installation utilisent `ldd`, `kreadconfig6` et `kwriteconfig6`. KDialog et FFprobe sont facultatifs.

| Système | Exemples de paquets de développement |
| --- | --- |
| Fedora | `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel` |
| Debian 13 | `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev` |

Pour un SDK extrait, utilisez `./build.sh -DDOLPHIN_SDK_ROOT=/chemin/vers/sdk/usr`. Relancez les tests avec `ctest --test-dir build --output-on-failure`.

**Validation de la V2.4.4** — Les 15 suites CTest ont réussi sous Fedora Kinoite 45 x86_64 avec Dolphin natif 26.12.0. Les contrôles d’affichage couvrent 51 cas à 100 % et les mêmes 51 à 150 %. Les tests de sélection incluent des dossiers avec sous-dossiers, avec et sans animations. Un profil de test a suivi le parcours 2.4.3 → 2.4.4 → 2.4.3 → 2.4.4. La liste des paquets Debian est indicative. Cette version n’a pas été validée sur un bureau Debian complet.

</details>

## Retour au mode natif

Fermez Dolphin avant de changer de mode. Exécutez la commande voulue depuis le kit, puis rouvrez Dolphin.

| Objectif | Commande |
| --- | --- |
| Retrouver l’interface native en gardant le design disponible | `python3 installer.py safe` |
| Vérifier la compatibilité et réactiver le design | `python3 installer.py enable` |
| Contrôler les modules installés | `python3 installer.py check` |
| Désinstaller le design | `python3 installer.py uninstall` |

Le menu des applications KDE propose aussi **Dolphin — Mode de secours** et **Réactiver Dolphin Design**. Le mode de secours reste actif après redémarrage et mise à jour. Il rétablit les préférences gérées par le design, dont la palette et les icônes d’origine.

<details>
<summary><strong>Fonctionnement du lanceur et contrôles de compatibilité</strong></summary>

Le lanceur de votre compte, `~/.local/bin/dolphin`, charge deux modules dans Dolphin avec `LD_PRELOAD`. Ils dépendent d’interfaces internes. L’exécutable système reste dans `/usr/bin/dolphin`. Le lanceur vérifie les empreintes des modules, la série de Dolphin et les dépendances. Il répète un essai hors écran après les changements pertinents. Ce contrôle au démarrage ne couvre pas toutes les interactions.

En cas d’échec, Dolphin démarre sans les modules. Les couleurs et les icônes peuvent rester actives. Le mode de secours les rétablit également. Après un changement de série de Dolphin, recompilez et réinstallez le design. Pour le style facultatif Union, utilisez `QT_STYLE_OVERRIDE=Union python3 installer.py check`.

</details>

<details>
<summary><strong>Données locales, partage des profils et effacement de l’historique</strong></summary>

Un profil JSON exporté contient les choix d’affichage et les options activées. Il exclut les chemins récents, les couleurs des dossiers, les groupes d’onglets et les favoris. Voici les emplacements XDG par défaut.

| Emplacement | Contenu |
| --- | --- |
| `~/.config/dolphin-design.json` | Préférences du design. |
| `~/.config/dolphin-folder-colors.json` | Chemins locaux et couleurs. Déplacer un dossier peut rompre l’association. |
| `~/.config/dolphin-{favorites,drives,sections}.ini` | Fichiers distincts pour les favoris, les lecteurs et les sections de la barre latérale. |
| `~/.local/state/dolphin-design/tabs.ini` | Jusqu’à 15 chemins locaux récents en clair, épingles et noms de groupes. La restauration des groupes dépend de la réouverture des mêmes onglets dans le même ordre. |
| `~/.local/state/dolphin-design/` | État de l’installation, journal des opérations et archives des conflits dans `backups/`. |
| `~/.local/share/dolphin-design-kit/` | Copie locale du kit. |

Faites un clic droit sur un onglet, puis choisissez **Dossiers récents → Effacer l’historique des dossiers**. Désactivez **Dossiers récents** dans les réglages pour arrêter l’enregistrement de nouveaux chemins. KDE gère son propre historique séparément. La désinstallation conserve le kit, les préférences, l’historique et les raccourcis d’installation et de désinstallation.

Le design suit la langue de la session. Utilisez `DOLPHIN_DESIGN_LANGUAGE=fr` ou `en` pour la remplacer. Les traductions natives de Dolphin dépendent des paquets de langue KDE.

</details>

---

**Dolphin Design** est un projet communautaire indépendant. Le code, les styles et les icônes du projet sont sous licence [GPL-2.0-or-later](LICENSE). Les palettes adaptées de KDE Breeze sont sous licence [LGPL-2.0-or-later](LICENSE.Breeze). Les crédits figurent dans chaque palette.

<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.3/banner.svg" width="100%" alt="Dolphin Design 2.3.0 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Regroupez vos onglets, colorez vos dossiers et parcourez vos disques dans Dolphin.</strong><br>
  Quatre thèmes, une barre commune et des aperçus rapides dans le gestionnaire de fichiers de KDE.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.3.0"><strong>Télécharger la V2.3.0</strong></a> &nbsp;·&nbsp;
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#compilation">Compilation</a> &nbsp;·&nbsp;
  <a href="#retour-au-mode-natif">Mode natif</a>
</p>

![Explorateur 11 avec le lecteur Projets surligné à la fois dans la barre latérale et dans Ce PC](docs/2.3/explorer-fr.png)

<p align="center"><sub>Explorateur 11 · Ce PC · Toutes les captures utilisent des dossiers d’exemple et des lecteurs simulés.</sub></p>

## Nouveautés de la V2.3

**Repérez le même lecteur dans les deux volets.** Survolez **Projets** dans la barre latérale pour éclairer sa vignette. Survolez la vignette pour retrouver sa ligne. Le repère de sélection reste sur le dossier ouvert.

- **Parcourez les sous-dossiers.** Dépliez un lecteur dans la barre latérale. De courtes transitions suivent la souris et les chevrons pivotent à l’ouverture et à la fermeture. Ces effets respectent le réglage des animations de KDE.
- **Identifiez les partitions.** Les volumes internes non montés sont regroupés dans une section repliée. Quand Linux identifie un disque physique commun, la description précise quel autre volume s’y trouve. Sélectionnez une partition pour consulter ses détails. Le bouton **Monter** demande le montage.
- **Filtrez même les groupes repliés.** Dans **Ce PC**, appuyez sur <kbd>Ctrl</kbd> + <kbd>F</kbd>. Les groupes contenant un résultat se déplient pendant la saisie. Effacez le filtre pour retrouver la disposition précédente.

## Premiers pas

| Téléchargement | Quelle archive choisir ? |
| --- | --- |
| [**Kit Linux x86_64**](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.3.0/dolphin-design-v2.3.0-linux-x86_64.tar.gz) | Compilé et testé sous **Fedora Kinoite 45** avec **Dolphin natif 26.12.0**. Nécessite Python 3.11 ou supérieur et les composants KDE. |
| [**Code source**](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.3.0/dolphin-design-v2.3.0-source.tar.gz) | Pour un autre environnement Linux natif, [compilez le projet](#compilation) avec ses bibliothèques Qt et KDE. Les versions Flatpak et Snap ne sont pas prises en charge. |

### Essayer avant installation

Téléchargez le kit Linux et [SHA256SUMS](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.3.0/SHA256SUMS) dans le même dossier. Ouvrez un terminal à cet emplacement et vérifiez que la commande indique `OK` pour le kit.

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

```bash
tar -xzf dolphin-design-v2.3.0-linux-x86_64.tar.gz
cd dolphin-design-2.3.0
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

## Thèmes

Ouvrez **Affichage → Thème**. Explorateur 11 conserve les onglets, la barre d’adresse, la recherche et les commandes au même endroit entre **Ce PC** et les dossiers. Pour retrouver cette disposition dans les autres thèmes, activez **Affichage → Configurer Dolphin Design… → Même barre dans Ce PC et les dossiers**.

| Graphite · Par défaut | Ardoise · Gris bleuté | Porcelaine · Clair |
| :---: | :---: | :---: |
| [![Dossiers colorés dans Graphite](docs/2.3/graphite-fr.png)](docs/2.3/graphite-fr.png) | [![Les mêmes dossiers dans Ardoise](docs/2.3/slate-fr.png)](docs/2.3/slate-fr.png) | [![Les mêmes dossiers dans Porcelaine](docs/2.3/porcelain-fr.png)](docs/2.3/porcelain-fr.png) |

**Personnalisez l’affichage.** Dans **Configurer Dolphin Design…**, ajustez la densité de la barre d’outils, la hauteur des lignes et la couleur d’accentuation. Vous pouvez aussi désactiver les **Animations de l’interface** ou importer un profil JSON. Vérifiez les réglages avant de valider, puis relancez Dolphin pour appliquer tous les changements.

## Raccourcis et gestes utiles

| Action | Comment faire |
| --- | --- |
| Consulter un fichier local | <kbd>Espace</kbd> ouvre l’aperçu des images, PDF et des 256 premiers Kio des fichiers texte UTF-8 ou JSON. <kbd>Échap</kbd> le ferme. <kbd>F11</kbd> affiche ou masque le panneau d’aperçu séparé. |
| Comparer deux dossiers | <kbd>F3</kbd> bascule en vue scindée. Si vous ouvrez **Ce PC** depuis cette vue, les deux dossiers restent dans l’onglet précédent. |
| Changer la présentation des lecteurs | Dans **Ce PC**, utilisez <kbd>Ctrl</kbd> + <kbd>1</kbd> pour la grille ou <kbd>Ctrl</kbd> + <kbd>3</kbd> pour la liste. Le tri des lecteurs est indépendant de celui des dossiers. |
| Organiser les onglets | Faites un clic droit sur un onglet pour l’épingler, créer un groupe ou réorganiser les groupes. Les commandes de fermeture groupée du design préservent les onglets épinglés. |
| Colorer un dossier | Sélectionnez un dossier local et ouvrez **Affichage → Couleur du dossier**. Vérifiez la cible indiquée en haut du menu. Pour annuler, choisissez **Rétablir l’icône du dossier**. |
| Affiner une recherche | Filtrez par type, date et taille. Un clic droit sur la sélection permet de copier les chemins, de renommer les fichiers ou de les mettre à la corbeille. Revérifiez la sélection si les résultats changent. |

## Compilation

Depuis la racine du [projet extrait](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.3.0/dolphin-design-v2.3.0-source.tar.gz) ou du dépôt Git, exécutez ces commandes dans un environnement correspondant au bureau cible.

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

**Validation de la V2.3.0.** Les neuf suites CTest ont réussi sous Fedora Kinoite 45 x86_64 avec Dolphin natif 26.12.0. Les contrôles d’affichage ont couvert 51 cas à chacune des échelles 100 % et 150 %. Un profil temporaire a été mis à jour de la V2.2.1 vers la V2.3.0, restauré en V2.2.1 puis mis à jour à nouveau. Les paquets Debian sont donnés à titre indicatif pour la compilation. Cette version n’a pas été validée sur un bureau Debian complet.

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

<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.6/banner.svg" width="100%" alt="Dolphin Design 2.6.0 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Quatre thèmes pour Dolphin, le gestionnaire de fichiers de KDE.</strong><br>
  Prévisualisez un thème, sauvegardez vos réglages et retrouvez Dolphin natif depuis une seule fenêtre.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.6.0"><strong>Télécharger la V2.6.0</strong></a> &nbsp;·&nbsp;
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#le-gestionnaire">Gestionnaire</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#compilation">Compilation</a> &nbsp;·&nbsp;
  <a href="#restauration">Restauration</a>
</p>

![Accueil de Dolphin Design avec l’aperçu d’Explorateur 11, les quatre thèmes et un point de restauration local](docs/2.6/manager-fr.png)

<p align="center"><sub>Accueil · Explorateur 11 actif · Les captures utilisent un profil de démonstration avec des dossiers, lecteurs et sauvegardes fictifs.</sub></p>

## Premiers pas

Utilisez votre compte habituel sous **KDE Plasma 6**, avec le Dolphin natif de votre distribution, Python 3.11 ou supérieur et Qt 6 Widgets. Le gestionnaire vérifie la session, l’architecture, les bibliothèques et la série de Dolphin avant l’installation. Les versions Flatpak et Snap de Dolphin ne sont pas prises en charge.

| Téléchargement | Utilisation |
| --- | --- |
| [Kit Fedora 45 · x86_64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.6.0/dolphin-design-2.6.0-fedora45-x86_64.tar.gz) | Compilé et testé sous Fedora Kinoite 45 avec Dolphin 26.12. Extrayez l’archive et ouvrez le gestionnaire. |
| [Code source · compilation locale](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.6.0/dolphin-design-2.6.0-source.tar.gz) | Pour une autre architecture, série de Dolphin ou combinaison de bibliothèques, [compilez sur votre machine](#compilation). |
| [Empreintes SHA-256](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.6.0/SHA256SUMS) | Enregistrez le fichier à côté de l’archive et lancez `sha256sum --check --ignore-missing SHA256SUMS` avant l’extraction. Vérifiez que le contrôle réussit pour votre archive. |

### Installer ou mettre à jour

Dans le dossier du kit extrait, ouvrez **install.desktop** ou exécutez la commande suivante sans `sudo`.

```bash
python3 installer.py gui
```

1. **Vérifiez la compatibilité** dans **Maintenance → Analyser**. Si les modules ne conviennent pas, compilez les sources sur la machine cible. Le gestionnaire peut suggérer des paquets. Il n’installe aucune dépendance système.
2. **Terminez les transferts** et fermez les fenêtres de Dolphin. Le service de fichiers de KDE peut rester actif en arrière-plan.
3. **Première installation** — Choisissez un thème dans **Accueil**, puis cliquez sur **Installer**. **Mise à jour** — Ouvrez le nouveau kit et choisissez **Mises à jour → Kit local → Appliquer**. Le gestionnaire crée un point de restauration si le design précédent est intact.
4. Lancez Dolphin depuis le menu des applications KDE. Vous y trouverez aussi **Dolphin Design** pour changer de thème ou restaurer une sauvegarde.

<details>
<summary><strong>Essayer avec un profil temporaire avant installation</strong></summary>

```bash
python3 preview.py --explorer
```

La démonstration ouvre **Ce PC** et **Documents** dans le thème Explorateur 11. Pour essayer Graphite, le thème par défaut, lancez `python3 preview.py`. Dans l’onglet du dossier personnel, sélectionnez `Bienvenue.txt` et appuyez sur <kbd>Espace</kbd> pour afficher l’aperçu rapide.

> [!WARNING]
> La démonstration affiche vos **vrais lecteurs** avec les droits de votre compte. Les modifications effectuées ailleurs touchent vos fichiers réels. Ne placez aucun fichier personnel dans le dossier temporaire. Il est normalement supprimé à la fermeture et peut disparaître au redémarrage.

</details>

<details>
<summary><strong>Installer depuis un terminal</strong></summary>

```bash
python3 installer.py diagnose
python3 installer.py install
python3 installer.py check
```

Lors de la première installation, ajoutez `--theme graphite`, `--theme slate`, `--theme porcelain` ou `--theme explorer` à la commande `install`. Le gestionnaire ajoute un lanceur, un raccourci, la palette et les icônes pour votre compte. Il conserve votre dossier de départ, la restauration des onglets et la confirmation de fermeture.

</details>

## Le gestionnaire

Utilisez <kbd>Alt</kbd> + <kbd>1</kbd> pour revenir à **Accueil**. Sélectionnez un thème pour le prévisualiser, puis choisissez **Appliquer le thème**. Le gestionnaire peut reprendre la palette du thème ou conserver Graphite.

| Mises à jour · Alt + 2 | Sauvegardes · Alt + 3 | Maintenance · Alt + 4 |
| :---: | :---: | :---: |
| [![Canaux stable et bêta avec les nouveautés en français](docs/2.6/updates-fr.png)](docs/2.6/updates-fr.png) | [![Deux sauvegardes locales dont la copie Atelier épinglée](docs/2.6/backups-fr.png)](docs/2.6/backups-fr.png) | [![Analyse, réparation et retour à Dolphin natif](docs/2.6/maintenance-fr.png)](docs/2.6/maintenance-fr.png) |
| Consultez GitHub à la demande et lisez les nouveautés en français ou en anglais. | Nommez une copie et épinglez-la pour la conserver au-delà de la limite choisie. | Analysez les modules, consultez le rapport local ou réparez le design. |

**Les mises à jour se font à votre demande.** Choisissez le canal stable ou bêta, puis **Vérifier**. Le gestionnaire contrôle la taille, l’empreinte SHA-256 et la structure de l’archive GitHub confirmée. Si aucun kit compatible n’est proposé, utilisez le code source. L’installation, la mise à jour et la restauration d’une version nécessitent une session Plasma 6 confirmée.

## Thèmes

![Explorateur 11 affiche les volumes internes, les partages réseau et un lecteur USB dans Ce PC](docs/2.4.4/explorer-fr.png)

<p align="center"><sub>Explorateur 11 · Ce PC · Survolez un lecteur pour le repérer dans les deux volets.</sub></p>

Ouvrez **Affichage → Thème**. Explorateur 11 conserve les onglets, la barre d’adresse, la recherche et les commandes au même endroit entre **Ce PC** et les dossiers. Pour retrouver cette disposition dans les autres thèmes, activez **Affichage → Configurer Dolphin Design… → Même barre dans Ce PC et les dossiers**.

| Graphite · Par défaut | Ardoise · Gris bleuté | Porcelaine · Clair |
| :---: | :---: | :---: |
| [![Dossiers colorés dans Graphite](docs/2.4.4/graphite-fr.png)](docs/2.4.4/graphite-fr.png) | [![Les mêmes dossiers dans Ardoise](docs/2.4.4/slate-fr.png)](docs/2.4.4/slate-fr.png) | [![Les mêmes dossiers dans Porcelaine](docs/2.4.4/porcelain-fr.png)](docs/2.4.4/porcelain-fr.png) |

Dans **Configurer Dolphin Design…**, ajustez la densité de la barre d’outils, la hauteur des lignes et la couleur d’accentuation. Choisissez des animations **Rapides**, **Équilibrées** (par défaut), **Fluides** ou au **Ralenti ×3**. Décochez **Animations de l’interface** pour les couper. Les profils JSON de la V2.3 restent compatibles. Vérifiez les réglages avant de valider, puis relancez Dolphin pour appliquer tous les changements.

## Sélectionner des fichiers

Passez en vue **Détails** avec <kbd>Ctrl</kbd> + <kbd>3</kbd>. Sur la capture, le rectangle reste entièrement dans la marge. Il traverse cinq dossiers et un fichier.

![Vue Détails avec six lignes sélectionnées depuis la marge et la barre d’actions en bas](docs/2.4.4/details-fr.png)

- **Pour sélectionner**, faites glisser la souris dans la marge ou dans l’espace après les noms, même sur une ligne déjà sélectionnée. Les flèches <kbd>→</kbd> et <kbd>←</kbd> permettent toujours de déplier et replier les dossiers lorsque cette fonction est activée.
- **Pour déplacer un élément**, saisissez son icône ou son nom. Dès que vous sélectionnez plusieurs éléments, la barre du bas permet de les copier, de les mettre à la corbeille ou de vider la sélection.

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

Depuis la racine du projet extrait ou du dépôt Git, exécutez ces commandes dans un environnement correspondant au bureau cible.

```bash
./build.sh
python3 preview.py
```

Le script compile le gestionnaire Qt et les deux modules, exécute CTest et prépare le kit dans `resources/`. Vous pouvez ensuite [installer le design](#installer-ou-mettre-à-jour).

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

**Validation locale** — 15 suites CTest réussies, dont 58 tests Python, sous Fedora Kinoite 45, x86_64, Plasma 6 et Dolphin natif 26.12. Les autres distributions sont couvertes par des simulations de détection. La compatibilité de chaque combinaison nécessite un test local.

</details>

## Restauration

- **Revenir à une sauvegarde** — Dans **Sauvegardes**, choisissez la copie puis **Restaurer**. Le gestionnaire vérifie les fichiers, puis rétablit le design et ses préférences. Le gestionnaire actuel reste en place.
- **Retrouver l’interface d’origine** — Dans **Maintenance**, choisissez **Repasser à Dolphin natif**. Utilisez ensuite **Réactiver le design** pour retrouver votre thème.
- **Désinstaller** — **Désinstaller le design** conserve le gestionnaire et les sauvegardes. **Tout supprimer** efface aussi les copies épinglées et exige de saisir `SUPPRIMER`.

> [!IMPORTANT]
> Les sauvegardes du design peuvent contenir les chemins de vos favoris et dossiers personnalisés. Gardez-les privées. Elles ne couvrent pas les documents. Le gestionnaire conserve par défaut les trois dernières copies, en plus des copies épinglées. Vous pouvez choisir une, trois ou cinq copies récentes.

<details>
<summary><strong>Commandes de récupération et de maintenance</strong></summary>

Fermez Dolphin avant de changer de mode. Exécutez la commande voulue depuis le kit, puis rouvrez Dolphin.

| Objectif | Commande |
| --- | --- |
| Retrouver l’interface native en gardant le design disponible | `python3 installer.py safe` |
| Vérifier la compatibilité et réactiver le design | `python3 installer.py enable` |
| Contrôler les modules installés | `python3 installer.py check` |
| Rétablir la version précédente vérifiée | `python3 installer.py rollback` |
| Désinstaller le design | `python3 installer.py uninstall` |
| Créer une copie épinglée | `python3 installer.py backup --name "Référence" --pinned` |
| Afficher les identifiants de sauvegarde | `python3 installer.py diagnose` |
| Vérifier et restaurer une copie | `python3 installer.py restore --id ID` |
| Vérifier puis réparer avec le kit de même version | `python3 installer.py audit` puis `python3 installer.py repair` |

La commande distincte `rollback` utilise une copie des modules créée lors d’une mise à jour compatible. La restauration vérifie les fichiers et leur démarrage, conserve le gestionnaire et les préférences et utilise cette copie une seule fois. Le mode natif rétablit les réglages gérés sans désinstaller le design. Si une opération est interrompue, utilisez **Récupérer** ou `python3 installer.py recover`. Après désinstallation, le kit local et le gestionnaire restent disponibles.

</details>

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
| `~/.local/state/dolphin-design/snapshots/` | Copies du design et des préférences. |
| `~/.local/share/dolphin-design-kit/` | Copie locale du kit. |

Faites un clic droit sur un onglet, puis choisissez **Dossiers récents → Effacer l’historique des dossiers**. Désactivez **Dossiers récents** dans les réglages pour arrêter l’enregistrement de nouveaux chemins. KDE gère son propre historique séparément. La désinstallation conserve le kit, les préférences, l’historique et le raccourci du gestionnaire.

Le design suit la langue de la session. Utilisez `DOLPHIN_DESIGN_LANGUAGE=fr` ou `en` pour la remplacer. Les traductions natives de Dolphin dépendent des paquets de langue KDE.

</details>

---

**Dolphin Design** est un projet communautaire indépendant. Le code, les styles et les icônes du projet sont sous licence [GPL-2.0-or-later](LICENSE). Les palettes adaptées de KDE Breeze sont sous licence [LGPL-2.0-or-later](LICENSE.Breeze). Les crédits figurent dans chaque palette.

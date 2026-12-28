<p align="center">
  <img src="resources/DolphinColorIcons/scalable/places/folder-home.svg" width="72" alt="">
</p>
<h1 align="center">Dolphin Design 2.2.1</h1>
<p align="center">
  Integrated tabs, folder colors and quick previews for KDE’s file manager.
</p>
<p align="center">
  <a href="#français"><strong>Français</strong></a> ·
  <a href="#preview-without-installing">Preview</a> ·
  <a href="#build-from-source">Build</a> ·
  <a href="#native-mode-and-removal">Recovery</a> ·
  <a href="#gallery">Gallery</a>
</p>

**2.2.1 for Fedora Kinoite 45 x86_64 with native Dolphin 26.12.0.** The instructions below apply to this source tree and locally built kits. The [gallery](#gallery) shows the original themes and compact layout. Dolphin Design is an independent community project.

## Preview without installing

Run `python3 preview.py` from the project directory. It uses a compiled kit in `resources/` or a preview-only build in `build/preview/`. For a source-only checkout, [build first](#build-from-source). In the home tab, select `Welcome.txt` and press **Space**. Try grouping the example tabs.

> [!WARNING]
> **Keep real files out of the preview folder.** The preview runs with your permissions, without a sandbox. Edits elsewhere affect real files. The temporary profile is normally removed on exit. When new or changed documents are detected, the demo keeps the folder and prints its temporary path. Files there may still be lost on reboot.

## What to try in 2.2.1

- Explorer 11 aligns the icons, labels and chevrons for **New**, **Sort** and **View**. Compact buttons center their icons. Favorites preserve the root label and literal ampersands. Image previews keep the extension and size visible for long names.
- In split view, clicking **This PC** opens it in a separate active tab to keep both folders visible when you return. **F3** remains available in folders. **Ctrl+1** and **Ctrl+3** switch the drive grid and list. Empty panes use Dolphin’s own message.
- Resizing keeps an unfinished search visible. In a narrow split, **Ctrl+F** temporarily replaces both paths with the search field. **Esc** restores the paths.

- **View → Theme → Explorer 11** adds a dark theme inspired by Windows 11. Tabs, navigation, the search field and the command row stay in place between This PC and folders. The drive filter and sort order remain independent of file search and sorting. Rename and Trash use native Dolphin commands. The bottom-right buttons switch between grid and list.
- **View → Dolphin Design settings → Same toolbar in This PC and folders** enables the same layout in existing themes. It starts off. Explorer 11 always uses the shared layout. The checkbox then controls the other themes. Graphite is still the default. Older presets keep their original layout.
- Run `python3 preview.py --explorer` to open This PC and Documents in a temporary profile. Use the regular preview for the original layout. Both variants use real drives and run with your account permissions.

- **This PC** in the original layout keeps the drive filter in the tab row. Press **Ctrl+F** to filter drives, and **Esc** to clear the filter. The location bar shows the matching count. Sort by name or switch between grid and list independently of normal folders. Open **… → View** to access themes and design settings.
- The sidebar folds the drive tree temporarily. Local storage, saved network locations and USB drives each have their own layout. Mount and eject controls appear when KDE offers the operation. Changing the filter or order does not open a share.

| Task | Where to start |
| --- | --- |
| Adjust the interface | **View → Dolphin Design settings…** offers automatic, compact or comfortable toolbars, 0–12 px of extra row height, an accent color and individual feature switches. Import a JSON preset, review it and click **OK** to apply it. Reopen Dolphin to apply every switch. |
| Color a folder | Select a local folder and open **View → Folder color**. Check the target path at the top of the menu. With no folder selected, the current folder may be used. Choose a swatch, a custom color or **Restore folder icon**. **View → Theme** changes the palette. |
| Organize tabs | Right-click a tab to pin it, create a named group or arrange tabs by group. The design’s bulk close commands skip pinned tabs. Dolphin still controls which tabs reopen. The tab menu also lists recent folders. |
| Inspect a file | Select one local file in the list and press **Space**. Quick Look supports PDFs, images supported by Qt and the first 256 KiB of UTF-8 text or JSON. Press **Esc** to close. **F11** toggles the separate preview panel. |
| Work on search results | Filter by type, date and size. Select several results, then right-click to copy paths, invert the selection, batch rename or move files to the trash where Dolphin permits. If results change, review the selection again. |

### Local data and privacy

The paths below use the default XDG directories. A shared JSON preset includes the display choices and feature switches. It excludes recent paths, folder colors, tab groups and favorites.

| Default location | Contents |
| --- | --- |
| `~/.config/dolphin-design.json` | Design preferences. |
| `~/.config/dolphin-folder-colors.json` | Local folder paths and their colors. Renaming or moving a folder can break the association. |
| `~/.local/state/dolphin-design/tabs.ini` | Up to 15 recent local paths in plain text, plus group names and pins indexed by a fingerprint of the ordered local tabs in each window. |
| `~/.config/dolphin-{favorites,drives,sections}.ini` | Separate files for favorites, drive preferences and sidebar sections. |
| `~/.local/state/dolphin-design/` | Installation record, transaction journal during changes and conflict archives under `backups/`. |

To erase this history, open the tab menu and choose **Recent folders → Clear folder history**. Disable **Recent folders** in the design settings to stop collecting new entries. Disabling the feature alone keeps past entries. Other KDE history is independent.

## Build from source

Use native Dolphin on Linux, Python 3.11+, Bash, CMake 3.20+, a build tool such as Make, C11 and C++20 compilers, Qt 6.8+ development files for Core, Gui, Widgets, Xml, Pdf and PdfWidgets, and KDE Frameworks 6 KIO. The interaction tests need the KIO file search and WebDAV workers, including the distribution’s KIO extras package. The launcher and installer use `ldd`, `kreadconfig6` and `kwriteconfig6`. KDialog notifications and FFprobe media durations are optional.

| Distribution | Development package examples |
| --- | --- |
| Fedora | `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel` |
| Debian 13 | `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev` |

Run `./build.sh` as a regular user in an environment matching your desktop. It builds both modules, runs CTest and stages the kit in `resources/`. The profile test uses a temporary home. Repeat the suite with `ctest --test-dir build --output-on-failure`. For extracted development files use `./build.sh -DDOLPHIN_SDK_ROOT=/path/to/sdk/usr`.

### Optional per-user installation

Close Dolphin and run `python3 installer.py install` without sudo, or open `install.desktop`. This also upgrades existing installations. The installer adds `~/.local/bin/dolphin`, a KDE entry and `~/.local/share/dolphin-design-kit/`. It changes the palette and icons, supplies missing layout defaults and respects your startup folder, tab restoration and close confirmation. During migration, it restores earlier startup preferences where the V1 values are still active.

The custom controls follow your session language. Set `DOLPHIN_DESIGN_LANGUAGE=fr` or `en` to override them. Dolphin uses KDE language packs.

### Native mode and removal

| KDE application menu | Equivalent command |
| --- | --- |
| Dolphin — Safe Mode | `python3 installer.py safe` |
| Re-enable Dolphin Design | `python3 installer.py enable` |
| Uninstall Dolphin Design | `python3 installer.py uninstall` |

**View → Dolphin Design settings… → Switch to native Dolphin** also requests a new native window. Existing windows stay open. Close all windows and reopen Dolphin to complete either switch.

Safe mode bypasses the modules across restarts and upgrades. It restores managed settings, including the original palette and icons. Re-enabling requires a successful compatibility check and preserves changes made in native mode.

Close Dolphin before removal. The uninstaller repairs the launch command in a customized KDE entry and reports the archive location for conflicting edits. Design preferences, history, the local kit and the installation and removal shortcuts remain available.

### Compatibility

Two modules loaded via `LD_PRELOAD` in Dolphin rely on private interfaces. The launcher checks module hashes, Dolphin’s release series and libraries. It caches successful checks and repeats an offscreen startup probe after relevant binary or Qt style changes. A different series or failed check starts Dolphin without the modules. Configured icons and colors can still apply. Safe mode also restores managed preferences.

Run `python3 installer.py check` to retest installed modules, or `QT_STYLE_OVERRIDE=Union python3 installer.py check` for Union. Rebuild and reinstall if necessary. The system executable is `/usr/bin/dolphin`.

See [test coverage](#versions) before using the kit on another desktop. Rebuild for a different Dolphin series. The startup probe cannot detect every later error. Flatpak and Snap are outside the current setup.

## Français

**Version 2.2.1 pour Fedora Kinoite 45 x86_64 avec Dolphin natif 26.12.0.** Dolphin Design personnalise le gestionnaire de fichiers de KDE. Les instructions concernent les sources et les kits compilés localement. La [galerie](#gallery) présente le panneau de réglages et la vue compacte.

### Essayer sans installer

Lancez `python3 preview.py` depuis le dossier du projet. La démo utilise le kit de `resources/` ou les modules de démonstration de `build/preview/`. Si vous avez uniquement les sources, compilez-les au préalable. Dans l’onglet du dossier personnel, sélectionnez `Bienvenue.txt` et appuyez sur **Espace**. Essayez ensuite de regrouper les onglets.

> [!WARNING]
> **Ne déplacez aucun vrai fichier dans le dossier d’exemple.** L’aperçu conserve les droits de votre compte. Toute modification en dehors de ce dossier touche les vrais fichiers. Le profil temporaire est normalement supprimé à la fermeture. Si la démo détecte des documents ajoutés ou modifiés, elle garde le dossier et affiche son chemin dans le terminal. Son contenu peut quand même disparaître au redémarrage.

### Découvrir la V2.2.1

- Explorateur 11 aligne les icônes, les libellés et les chevrons de **Nouveau**, **Trier** et **Affichage**. Les boutons compacts centrent leur icône. Les favoris affichent la racine et les esperluettes. L’aperçu conserve l’extension et la taille des images aux noms longs.
- En vue scindée, un clic sur **Ce PC** ouvre un onglet actif séparé pour conserver les deux dossiers. **F3** reste disponible dans les dossiers. **Ctrl+1** et **Ctrl+3** basculent entre grille et liste des lecteurs. Les volets vides utilisent le message de Dolphin.
- La saisie reste visible au redimensionnement. Dans une vue scindée étroite, **Ctrl+F** remplace temporairement les deux chemins par le champ de recherche. **Échap** rétablit les chemins.

- **Affichage → Thème → Explorateur 11** ajoute un thème sombre inspiré de Windows 11. Les onglets, le chemin, la recherche et les commandes gardent leur place entre **Ce PC** et les dossiers. Les volumes ont une présentation plus compacte. Les actions de gestion de fichiers restent désactivées dans **Ce PC**. Les deux boutons en bas à droite permettent de passer de la grille à la liste.
- **Affichage → Configurer Dolphin Design… → Même barre dans Ce PC et les dossiers** permet de conserver les cartes de Graphite, Ardoise ou Porcelaine tout en stabilisant la navigation. Cette option est désactivée par défaut. Explorateur 11 conserve toujours la barre commune. Sa case « Unifier aussi les barres des autres thèmes » règle uniquement les autres thèmes. Les anciens préréglages conservent leur présentation.
- La commande `python3 preview.py --explorer` ouvre **Ce PC** et **Documents** dans un profil temporaire. La commande habituelle garde Graphite. Les lecteurs affichés sont réels et les actions sur ceux-ci utilisent les droits de votre compte.

- Dans **Ce PC**, **Ctrl+F** place le curseur dans le filtre des lecteurs. **Échap** efface le filtre. Le chemin indique le nombre de résultats et le volet conserve le total des lecteurs. La commande **Trier** et les vues grille et liste sont indépendantes de la présentation des dossiers. Les thèmes et les préférences restent accessibles via **… → Affichage**.
- L’arborescence des lecteurs se replie temporairement. Les disques internes, les partages réseau et les lecteurs USB ont chacun leur disposition. Les commandes de montage, démontage et éjection dépendent des opérations proposées par KDE. Le tri et le filtrage ne contactent pas les partages.

- **Affichage → Configurer Dolphin Design…** règle la densité des barres, la hauteur supplémentaire par ligne de 0 à 12 px et la couleur d’accentuation. Activez les fonctions utiles, importez ou exportez un profil JSON et validez avec **OK**. Relancez Dolphin pour appliquer toutes les options.
- **Affichage → Couleur du dossier** propose huit teintes, une couleur personnalisée et le retour à l’icône d’origine. Vérifiez le chemin affiché en haut du menu. Sans dossier local sélectionné, le réglage peut viser le dossier courant. **Affichage → Thème** permet de choisir Graphite sombre, Ardoise, Porcelaine, Explorateur 11 ou le thème système.
- Faites un **clic droit sur un onglet** pour l’épingler, créer un groupe ou ranger les onglets par groupe. Les commandes de fermeture groupée du design épargnent les onglets épinglés. La réouverture des onglets au démarrage dépend toujours de vos préférences Dolphin.
- **Espace** ouvre l’aperçu rapide d’un fichier local sélectionné. Il prend en charge les PDF, les images reconnues par Qt et les premiers 256 Kio des fichiers texte UTF-8 ou JSON. **Échap** ferme l’aperçu. **F11** affiche ou masque le volet d’aperçu.
- Dans la **recherche**, filtrez par type, date et taille. Sélectionnez plusieurs résultats et faites un clic droit pour copier les chemins, inverser la sélection, renommer les éléments ou les mettre à la corbeille selon les actions disponibles. Vérifiez à nouveau la sélection si les résultats changent.

### Préférences et historique

Les emplacements suivants correspondent aux répertoires XDG par défaut.

- `~/.config/dolphin-design.json` contient les préférences du panneau. L’export JSON comprend les réglages visuels et les options, sans les chemins récents, les couleurs des dossiers, les groupes ni les favoris.
- `~/.config/dolphin-folder-colors.json` associe les couleurs aux chemins locaux. Un déplacement ou un renommage peut rompre cette association.
- `~/.local/state/dolphin-design/tabs.ini` contient jusqu’à 15 chemins locaux récents en clair. Les groupes et les épingles sont associés à une empreinte des onglets locaux de chaque fenêtre, dans leur ordre d’ouverture. Dans le menu des onglets, choisissez **Dossiers récents → Effacer l’historique des dossiers**. Désactivez ensuite **Dossiers récents** dans les préférences pour arrêter l’enregistrement. La désactivation seule conserve les entrées existantes.
- Les fichiers `dolphin-favorites.ini`, `dolphin-drives.ini` et `dolphin-sections.ini` dans `~/.config/` conservent les favoris, les préférences des lecteurs et la barre latérale.

### Compilation et installation facultative

Prévoyez Dolphin natif sous Linux, Python 3.11+, Bash, CMake 3.20+, Make ou équivalent, des compilateurs C11 et C++20, Qt 6.8+ et KIO de KDE Frameworks 6. Consultez les [paquets de développement](#build-from-source). Les essais interactifs nécessitent les modules de recherche et WebDAV de KIO, dont le paquet KIO Extras de votre distribution. Le lanceur et l’installateur utilisent `ldd`, `kreadconfig6` et `kwriteconfig6`. KDialog et FFprobe sont facultatifs.

1. Lancez `./build.sh` sans sudo dans un environnement correspondant au bureau cible. Le script compile les modules, exécute CTest et prépare le kit dans `resources/`. Le test du profil utilise un dossier personnel temporaire.
2. Pour installer ou mettre à jour le design dans votre compte, fermez Dolphin puis lancez `python3 installer.py install` ou ouvrez `install.desktop`. Le programme ajoute `~/.local/bin/dolphin`, une entrée KDE et un kit local dans `~/.local/share/dolphin-design-kit/`.
3. Relancez Dolphin. La première installation change la palette et les icônes et complète les réglages visuels absents. Elle respecte le dossier de départ, la restauration des onglets et la confirmation de fermeture. La migration rétablit les anciennes préférences si elles portent encore la valeur imposée par la V1.

Les commandes suivent la langue de la session. Utilisez `DOLPHIN_DESIGN_LANGUAGE=fr` ou `en` pour la remplacer. Les traductions natives dépendent des paquets KDE.

### Mode de secours et désinstallation

| Menu des applications KDE | Commande équivalente |
| --- | --- |
| Dolphin — Mode de secours | `python3 installer.py safe` |
| Réactiver Dolphin Design | `python3 installer.py enable` |
| Désinstaller le design de Dolphin | `python3 installer.py uninstall` |

**Affichage → Configurer Dolphin Design… → Revenir à Dolphin natif** demande aussi l’ouverture d’une fenêtre native. Les fenêtres existantes restent ouvertes. Fermez-les toutes puis relancez Dolphin pour terminer le changement de mode.

Le mode de secours désactive les modules même après une mise à niveau et rétablit les réglages gérés, dont la palette et les icônes. La réactivation vérifie la compatibilité puis reprend les réglages du design en respectant les changements effectués en mode natif.

Fermez Dolphin avant la désinstallation. Le programme répare la commande du raccourci KDE personnalisé. En cas de conflit, il conserve vos modifications et les originaux sous `~/.local/state/dolphin-design/backups/`. Les préférences, l’historique, le kit local et les raccourcis d’installation et de désinstallation restent disponibles.

### Compatibilité

Les deux modules chargés avec `LD_PRELOAD` dans Dolphin dépendent d’interfaces internes. Le lanceur vérifie les empreintes des modules, la version de Dolphin et les bibliothèques. Il met en cache les contrôles réussis et répète un essai hors écran quand un binaire ou un style Qt surveillé change. En cas d’échec ou de changement de série de Dolphin, Dolphin démarre sans les modules. Les couleurs et les icônes peuvent rester actives. Le mode de secours rétablit aussi les préférences gérées.

Relancez le contrôle avec `python3 installer.py check` ou, pour le style facultatif Union, `QT_STYLE_OVERRIDE=Union python3 installer.py check`. Si nécessaire, recompilez et réinstallez. L’exécutable système est `/usr/bin/dolphin`.

Les neuf suites ont réussi sur Fedora avec la version 2.1.0. Pour les essais antérieurs et leurs limites, consultez le [bilan des tests de la version 2.0.0](docs/validation-2.0.0-fr.md) avant de changer de bureau. Un changement de série de Dolphin nécessite une recompilation. Le contrôle au démarrage ne couvre pas toutes les interactions. Flatpak et Snap sortent du cadre prévu.

<a id="versions"></a>

### V2 tests · Essais de la V2

| Environment · Environnement | Coverage · Portée |
| --- | --- |
| Fedora Kinoite 45 x86_64 · KWin Wayland · Dolphin 26.12.0 | 2.2.1 · 9 suites CTest · Commandes, recherche, vue scindée, profils et changement de thème à chaud |
| Fedora Kinoite 45 x86_64 · KWin Wayland · Dolphin 26.12.0 · Qt 6.12.1 · KIO 6.33.0 | 2.1.0 · 9 CTest suites including 38 Python cases · Kit stable, 9 suites CTest dont 38 tests Python |
| Debian 13 packages · Dolphin 25.04.3 · Qt 6.8.2 · KIO 6.13.0 | Separate build with extracted libraries, offscreen on Fedora · Compilation séparée et essais hors écran sur Fedora avec les bibliothèques extraites |

The tests use disposable profiles. They cover concurrent Dolphin processes, duplicate tab state, native search selection, a loopback WebDAV failure and recovery, and a mounted USB SSD. Device removal, replacement, CIFS, NFS, SSHFS and SMB rows use simulated events. A separate check verifies native fallback when the Fedora kit sees a different Dolphin series.

Les tests utilisent des profils temporaires. Le [rapport en français](docs/validation-2.0.0-fr.md) distingue les essais réels des simulations. Les groupes et les épingles sont restaurés lorsque Dolphin rouvre les mêmes dossiers dans le même ordre. Si deux fenêtres ont des onglets identiques, les états sont attribués dans l’ordre d’ouverture.

### Historical versions · Environnements de la V1

| 1.4.0 only · 1.4.0 uniquement | Environment · Environnement |
| --- | --- |
| Fedora Kinoite 45 x86_64 | Virtual KWin Wayland · Dolphin 26.12.0 · Qt 6.12.1 · KIO 6.33.0 · Breeze & Union |
| Debian 13 x86_64 | Qt 6.8.2 · KF6 6.13 · Modules built with Debian headers and tested on Fedora · Modules compilés avec les en-têtes Debian et essayés sur Fedora |

A full Debian desktop session remains untested. Les essais sur un bureau Debian complet restent à faire.

<a id="gallery"></a>

## Gallery · Galerie

**Dolphin Design 2.0.0** · Preview with sample files · Démo sur des fichiers d’exemple

| Compact layout · Vue compacte | Preferences · Réglages |
| --- | --- |
| ![Dolphin Design 2.0.0 — 580 px](docs/v2-compact-fr.png) | ![Dolphin Design 2.0.0 — Réglages](docs/v2-settings-fr.png) |

**Dolphin Design 1.4.0** · Sample files and simulated drives · Fichiers d’exemple et lecteurs simulés.

![Dolphin Design 1.4.0 — Graphite](docs/graphite.png)

| Slate · Ardoise | Porcelain · Porcelaine |
| --- | --- |
| ![Dolphin Design 1.4.0 — Slate](docs/slate.png) | ![Dolphin Design 1.4.0 — Porcelain](docs/porcelain.png) |

[Tabs · Onglets](docs/compact.png) · [Search · Recherche](docs/search.png) · [Sort · Trier](docs/sort.png) · [Drives · Lecteurs](docs/drives.png) · [PDF 580 px](docs/pdf-compact.png) · [PDF 1 100 px](docs/pdf-wide.png)

### License · Licence

Project code, styles and icons · Code, styles et icônes du projet — [GPL-2.0-or-later](LICENSE).
Color schemes adapted from KDE Breeze · Palettes dérivées de KDE Breeze — [LGPL-2.0-or-later](LICENSE.Breeze). Credits are included in each color scheme.

Independent community project · Projet communautaire indépendant de KDE.

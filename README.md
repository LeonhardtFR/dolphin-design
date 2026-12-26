<p align="center">
  <img src="resources/DolphinColorIcons/scalable/places/folder-home.svg" width="72" alt="">
</p>
<h1 align="center">Dolphin Design</h1>
<p align="center">
  A new look for KDE’s file manager, with integrated tabs, colorful icons and three themes.
</p>
<p align="center">
  <a href="#install"><strong>Install v1.4.0</strong></a> &nbsp; · &nbsp;
  <a href="#new-in-140">What’s new</a> &nbsp; · &nbsp;
  <a href="#themes">Themes</a> &nbsp; · &nbsp;
  <a href="#compact-layout">580 px layout</a> &nbsp; · &nbsp;
  <a href="#build-from-source">Build from source</a> &nbsp; · &nbsp;
  <a href="#français">Français</a>
</p>

![Graphite theme with three tabs, a favorites sidebar and a grid of color-coded folders and files](docs/graphite.png)

**Graphite** · Dark gray surfaces, warm folder icons and a separate row for file actions. Tabs share the title bar with window controls, leaving the full navigation row for the path and search field.

## Themes

Open **View → Theme** to switch palettes. Select a screenshot to see it at full size.

| [**Slate**](docs/slate.png) · Slate blue | [**Porcelain**](docs/porcelain.png) · Warm white |
| :--- | :--- |
| [![Slate with a PDF preview to the right of the file list](docs/slate.png)](docs/slate.png) | [![Porcelain in grid view with colorful file types](docs/porcelain.png)](docs/porcelain.png) |

## New in 1.4.0

- **Search and sorting.** Clear individual filters in place or reset them all. The results show a shared folder once. The Sort menu keeps five common choices at the top and groups the remaining criteria in a submenu.
- **Keyboard and path.** A visible outline follows keyboard focus across New, New Tab and the tab list. The path bar keeps the current folder and a useful part of its parent in narrow windows.
- **Files and previews.** When columns get tight, file sizes move below the names. The grid highlights differences between similar names. PDF thumbnails follow your KDE preview settings, and the compact preview gives more space to the page.
- **Drives.** Expand grouped parent folders to inspect a deep path. This PC shows the number of drives and keeps each drive’s options beside its capacity. Bars show used space, with free space printed below.

| Search · 580 px | Sort · 282 × 371 px |
| :--- | :--- |
| [![Three PDF matches, removable filters and a Clear all button](docs/search.png)](docs/search.png) | [![Sort by name, size, dates or type, with additional criteria in a submenu](docs/sort.png)](docs/sort.png) |

<details>
<summary><strong>See This PC with internal, network and USB drives</strong></summary>

![Four simulated drives with individual menus and a usage bar for the system drive](docs/drives.png)

The screenshots show Dolphin Design 1.4.0 in English and French with sample files and simulated drives. In an English session, the **This PC** tab can still read **Ce PC**.

</details>

## Working with files

- **Make the sidebar yours.** Drag sections into place and collapse the ones you rarely use. Dolphin remembers the arrangement.
- **Choose where a drive opens.** Right-click a drive to set its starting folder. The system drive opens your home folder by default.
- **Preview documents.** Select an image or PDF and open **Preview**. The preview moves below the list when there is too little space beside it.
- **Move through your history.** Swipe horizontally on a supported touchpad to see the destination before navigating.

## Compact layout

Both windows below are **580 px wide**. Select a screenshot to see it at full size.

| Seven tabs · Graphite | PDF preview · Slate |
| :--- | :--- |
| [![Two visible tabs, a +5 menu and a long path in a 580-pixel window](docs/compact.png)](docs/compact.png) | [![A four-page PDF below the file list with page and zoom controls on the right](docs/pdf-compact.png)](docs/pdf-compact.png) |
| The sidebar folds into an icon rail. Open **+5** to reach the other five tabs. | Page controls move beside the document, leaving more height for the page. |

<details>
<summary><strong>See the same PDF at 1,100 px</strong></summary>

The document opens to the right of the file list. Its controls move below the page.

![Graphite with a wide PDF preview and page controls below the document](docs/pdf-wide.png)

</details>

## Install

Dolphin Design 1.4.0 supports English and French. The custom controls follow your session language, with English as the fallback. Native Dolphin text uses KDE’s own language packs.

1. In **Releases → v1.4.0 → Assets**, choose `dolphin-design-v1.4.0-linux-x86_64.tar.gz` for the tested Fedora setup below. On other native KDE installations, download `dolphin-design-v1.4.0-source.tar.gz` and [build locally](#build-from-source). Both archives have checksums in `SHA256SUMS`.
2. Extract the entire folder, close Dolphin and open **Install Dolphin Design** (`install.desktop`). KDE may ask you to trust the launcher. You can also run `python3 installer.py install` as your regular user.
3. Start Dolphin again. A new installation opens your home folder with tab restoration disabled.

**Upgrading from an earlier version?** Install over your existing version. The installer keeps your original backup, active theme, sidebar order and collapsed sections. It copies favorite folders and drive settings to their new filenames if those files do not exist yet.

### Compatibility

| Environment | Verified for v1.4.0 |
| :--- | :--- |
| Fedora Kinoite 45 · x86_64 · Plasma · virtual KWin Wayland | Dolphin 26.12.0, Qt 6.12.1, KIO 6.33.0. Installation, upgrade, removal, three themes with Breeze and Union at 580 and 1,100 px with 100% and 125% scaling, seven tabs, search cancellation and multi-page PDF preview. |
| Debian 13 development packages · x86_64 | Compiled and linked against Qt 6.8.2 and KF6 6.13. The resulting modules passed the test suite on the Fedora host. A Debian desktop session remains untested. |
| Other Linux desktops with native Dolphin and Qt 6 | Build and test locally. Distribution packages and private Dolphin interfaces can differ. |

The launcher expects a native Linux installation of Dolphin, Python 3.11+, `ldd`, `kreadconfig6` and `kwriteconfig6`. Flatpak and Snap are outside the tested setup. KDialog provides optional desktop notifications. FFprobe enables media duration detection.

### KDE Union

The design follows the active Qt Widgets style. It works with Breeze and the experimental **Union** plugin tested on Plasma 6.8.4. The three color schemes remain available with either engine. Union is optional and its [Qt Widgets integration is still evolving](https://blogs.kde.org/2026/08/28/this-week-in-plasma-qtwidgets-apps-join-the-union/).

If your distribution ships the plugin, run `QT_STYLE_OVERRIDE=Union python3 installer.py check` to test the installed design with Union in an isolated profile. CMake also registers a separate startup test when it finds `UnionWidgetsStyle.so`. The test checks that Dolphin loaded the plugin. No change to your global KDE style is required.

### After a system update

Dolphin Design loads two native modules with `LD_PRELOAD` for the Dolphin process. The launcher checks local file metadata on startup. When a monitored binary changes, it verifies the modules, Dolphin release series and libraries. It runs a separate, offscreen startup test for changed binaries within the same series. A successful check is cached.

> [!IMPORTANT]
> The modules use private Dolphin interfaces. A startup check cannot guarantee every interaction after an update. A different release series or a failed check starts Dolphin without the modules. Installed color and icon settings can still apply.

Run `python3 installer.py check` to test the installed modules again. If needed, rebuild with `./build.sh` and reinstall. You can open the system executable directly with `/usr/bin/dolphin`.

### Uninstall

Close Dolphin and open **Uninstall Dolphin Design** from the KDE application menu or run `python3 installer.py uninstall`. The installer restores the original managed settings and reports edited files it keeps. Favorites, drive preferences, the local kit and both menu shortcuts stay available for reinstallation.

## Build from source

Use a C11 and C++20 compiler, CMake 3.20+, a build tool such as Make, Bash and the development packages for Qt 6.8+ (Core, Gui, Widgets, Xml, Pdf and PdfWidgets) and KDE Frameworks 6 KIO. Build in an environment matching the desktop where you will run Dolphin.

| Distribution | Development package names |
| :--- | :--- |
| Fedora | `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel` |
| Debian 13 | `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev` |

From the repository root, as your regular user, run

```sh
./build.sh
python3 installer.py install
python3 installer.py check
```

The build script configures CMake, builds both modules, runs CTest, then stages the modules and a compatibility manifest in `resources/`. Packaging environments with extracted development files can pass `-DDOLPHIN_SDK_ROOT=/path/to/sdk/usr`. Native builds use Qt and KDE CMake packages.

### Tests

Run `ctest --test-dir build --output-on-failure` to repeat the local tests. The suite covers translation keys, text contrast in all three themes, style changes, updates and fallback arguments. It opens Dolphin offscreen and checks installation, upgrade and removal under a temporary home directory. The profile test requires an unprivileged user. No account, external test service or network access is required.

### Make a fork

| To change | Start here |
| :--- | :--- |
| Tabs and window controls | [Tab layout](src/dolphin-header.h) · [Window controls](src/dolphin-window-chrome.h) |
| Sidebar and drives | [Sidebar](src/dolphin-sidebar.h) · [Drive tree](src/dolphin-drive-tree.h) |
| Finding and organizing files | [Search filters](src/dolphin-search.h) · [Sort menu](src/dolphin-sort.h) · [File names](src/dolphin-item-layout.h) |
| Colors, spacing and icons | [Themes](src/dolphin-theme.h) · [Stylesheet](resources/module/style.qss) · [Icons](resources/DolphinColorIcons/) |
| Language | [French catalog](resources/i18n/fr.json) · Set `DOLPHIN_DESIGN_LANGUAGE=en` or `fr` to override the custom controls |
| Updates and installation | [Launcher checks](resources/module/runtime.py) · [Installer](installer.py) · [CMake](CMakeLists.txt) · [Tests](tests/) |

## Français

Dolphin Design réunit les onglets et les commandes de fenêtre sur une ligne. Choisissez **Graphite sombre**, **Ardoise** ou **Porcelaine** dans **Affichage → Thème**. Déplacez les sections de la barre latérale, ouvrez **Ce PC** pour choisir le dossier de départ de chaque lecteur et utilisez **Aperçu** pour parcourir un PDF.

**Nouveautés de la 1.4.0**

- Les filtres de recherche s’effacent directement ou tous ensemble. Les résultats indiquent une seule fois leur dossier commun. Trier garde cinq critères à portée de main et regroupe les autres dans un sous-menu.
- Un contour suit le focus clavier sur Nouveau, Nouvel onglet et la liste des onglets. Dans une petite fenêtre, le chemin conserve le dossier actif et le début du dossier parent quand la place le permet.
- La taille passe sous le nom en liste étroite. La grille souligne les différences entre les noms proches et respecte les préférences KDE pour les miniatures PDF. En petite fenêtre, l’aperçu laisse plus de hauteur à la page.
- Les parents regroupés dans une arborescence profonde se déplient à la demande. Ce PC indique le nombre de lecteurs et rapproche leurs options de la capacité. Les jauges montrent la part utilisée, le texte indique l’espace libre.

![Vue Ce PC avec quatre lecteurs de démonstration et la capacité du disque système](docs/drives.png)

Les captures ont été réalisées en français et en anglais avec des fichiers de démonstration et des lecteurs simulés. [Voir la recherche à 580 px](docs/search.png) · [Voir le menu Trier](docs/sort.png)

Dolphin affiche le nombre d’onglets masqués et distingue les variantes d’un même nom dans la recherche. Dépliez **Ce PC** dans le volet latéral pour accéder directement aux disques internes, aux partages réseau et aux périphériques USB. La flèche déplie les dossiers et le nom ouvre le lecteur. La vue principale garde les trois catégories. Quand l’aperçu passe en bas, le bouton d’agrandissement permet de lire le document puis de retrouver la taille précédente. **Ajusté** ramène le zoom à la page entière.

**Captures de la 1.4.0** · [Sept onglets à 580 px](docs/compact.png) · [Aperçu PDF à 580 px](docs/pdf-compact.png) · [Même document à 1 100 px](docs/pdf-wide.png)

### Installation et mise à niveau

1. Dans **Releases → v1.4.0 → Assets**, choisissez `dolphin-design-v1.4.0-linux-x86_64.tar.gz` pour la configuration Fedora testée. Sur une autre distribution KDE, utilisez `dolphin-design-v1.4.0-source.tar.gz` et [compilez localement](#compilation-et-vérifications). Les empreintes des deux archives figurent dans `SHA256SUMS`. Extrayez le dossier complet.
2. Fermez Dolphin. Ouvrez **Installer le design de Dolphin** (`install.desktop`) ou exécutez `python3 installer.py install` sans sudo. Si une version précédente est déjà installée, installez la nouvelle version directement par-dessus.
3. Relancez Dolphin. La première installation ouvre le dossier personnel. Une mise à niveau conserve notamment le thème, les favoris, l’ordre des sections et les préférences des lecteurs.

Les commandes ajoutées et les messages de l’installateur suivent la langue de votre session. Utilisez `DOLPHIN_DESIGN_LANGUAGE=fr` ou `en` pour forcer la langue de ces éléments. Les menus natifs dépendent des traductions KDE.

### Compilation et vérifications

La version 1.4.0 a été testée sur **Fedora Kinoite 45 x86_64** à 580 et 1 100 px, à 100 % et 125 %, avec Dolphin 26.12.0, Qt 6.12.1 et KIO 6.33.0. Les modules compilés avec les bibliothèques de Debian 13 ont également passé les tests sur Fedora. L’exécution dans une session Debian reste à vérifier.

**Union** reste facultatif. Les trois palettes fonctionnent avec Breeze et le module Qt Widgets expérimental d’Union testé sous Plasma 6.8.4. Pour vérifier ce dernier sans changer le style du bureau, lancez `QT_STYLE_OVERRIDE=Union python3 installer.py check`. Le test contrôle le chargement effectif du module.

Pour une autre distribution KDE, installez les [dépendances de compilation](#build-from-source) et lancez `./build.sh`, puis `python3 installer.py install`. CMake et CTest vérifient les modules localement, y compris le démarrage de Dolphin hors écran et la restauration dans un profil temporaire.

Après une mise à jour de la même série de Dolphin, le lanceur teste les nouveaux binaires avant de réactiver les modules. Si le test échoue ou que la série change, Dolphin démarre sans les modules. Les couleurs et les icônes peuvent rester actives. Les interfaces internes de Dolphin évoluent et le test de démarrage ne couvre pas toutes les interactions. Lancez `python3 installer.py check` pour refaire le contrôle. Si nécessaire, recompilez et réinstallez.

### Désinstallation

Fermez Dolphin et lancez **Désinstaller le design de Dolphin** depuis le menu KDE ou exécutez `python3 installer.py uninstall`. Le programme restaure les réglages gérés et signale les fichiers modifiés qu’il conserve. Les favoris, les préférences des lecteurs, le kit local et les deux raccourcis restent disponibles pour une réinstallation.

---

### License · Licence

Project code, styles and icons · Code, styles et icônes du projet — [GPL-2.0-or-later](LICENSE).
Color schemes adapted from KDE Breeze · Palettes dérivées de KDE Breeze — [LGPL-2.0-or-later](LICENSE.Breeze). Credits are included in each color scheme.

Independent community project · Projet communautaire indépendant de KDE.

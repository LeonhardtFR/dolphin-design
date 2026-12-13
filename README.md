<p align="center">
  <img src="sauvegarde/DolphinColorIcons/scalable/places/folder-home.svg" width="72" alt="">
</p>
<h1 align="center">Dolphin Design</h1>
<p align="center">
  A new look for KDE’s file manager, with integrated tabs, colorful icons and three themes.
</p>
<p align="center">
  <a href="#install"><strong>Install v1.0.0</strong></a> &nbsp; · &nbsp;
  <a href="#themes">Themes</a> &nbsp; · &nbsp;
  <a href="#build-from-source">Build from source</a> &nbsp; · &nbsp;
  <a href="#français">Français</a>
</p>

![Graphite theme with three tabs, a favorites sidebar and a grid of color-coded folders and files](docs/graphite.png)

**Graphite** · Dark gray surfaces, warm folder icons and a separate row for file actions. Tabs share the title bar with window controls, leaving the full navigation row for the path and search field.

## Themes

Open **Affichage → Thème** to switch palettes. Select a screenshot to see it at full size.

| [**Ardoise**](docs/ardoise.png) · Slate blue | [**Porcelaine**](docs/porcelaine.png) · Warm white |
| :--- | :--- |
| [![Ardoise in list view with file sizes and modification times](docs/ardoise.png)](docs/ardoise.png) | [![Porcelaine in grid view with colorful file types](docs/porcelaine.png)](docs/porcelaine.png) |

## Working with files

- **Make the sidebar yours.** Drag sections into place and collapse the ones you rarely use. Dolphin remembers the arrangement.
- **Choose where a drive opens.** Expand **Ce PC** to browse internal drives, network locations and removable devices. Right-click a drive to set its starting folder.
- **Preview documents.** Select an image or PDF and open **Aperçu** to inspect it alongside the file list.
- **Move through your history.** Swipe horizontally on a supported touchpad to see the destination before navigating.

<details>
<summary><strong>See the 580 px layout</strong> · Compact sidebar and list view</summary>

The sidebar folds into an icon rail. Extra tabs move into the tab menu so the active folder stays visible.

![Compact list view in a 580-pixel window](docs/compact.png)

</details>

## Install

**v1.0.0** was tested on Fedora Kinoite 45 x86_64 with KDE Plasma on Wayland, Dolphin 26.12.0, Qt 6.12.1 and KIO 6.33.0. Custom controls and installer messages are currently in French.

1. Open **Releases → v1.0.0 → Assets** and download **`dolphin-design-v1.0.0-linux-x86_64.tar.gz`**. Extract the entire folder.
2. Close Dolphin, then open **Installer le design de Dolphin** from the extracted folder. KDE may ask you to trust the launcher.
3. Start Dolphin again. New sessions open in your home folder with tab restoration disabled.

Prefer the terminal? Run `python3 gerer.py install` from the extracted folder as your regular user. The installer checks the hashes of Dolphin and its libraries. If your build differs, see [Build from source](#build-from-source).

### Uninstall

Close Dolphin and run **Désinstaller le design de Dolphin** from KDE’s application menu, or run `python3 gerer.py uninstall` from the extracted folder. The installer restores managed settings, reports files edited since installation and keeps those edits. Favorites, per-drive preferences and both menu shortcuts stay available for reinstallation.

## Build from source

Use a Fedora development environment matching the target system. You’ll need Dolphin, Python 3.11+, Bash, GNU coreutils, KDE’s `kreadconfig6` and `kwriteconfig6`, plus the following build dependencies.

```sh
sudo dnf install gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel
```

From the repository root, build the modules and install as your regular user.

```sh
./build.sh
python3 gerer.py install
```

On an immutable desktop, build in an environment with the same Dolphin and KDE binaries as the host. Run the installer on the host. KDialog provides desktop notifications and ffprobe enables media duration detection.

> [!IMPORTANT]
> The launcher loads two native modules into Dolphin using `LD_PRELOAD`. They rely on private interfaces. After a system update, the launcher falls back to Dolphin without the modules if the binaries change. Test a new build in a separate profile before reinstalling.

### Make a fork

| To change | Start here |
| :--- | :--- |
| Tabs and window controls | [Tab layout](sources/dolphin-header.h) · [Window controls](sources/dolphin-window-chrome.h) |
| Sidebar and drives | [Sidebar](sources/dolphin-sidebar.h) · [Drive tree](sources/dolphin-drive-tree.h) |
| Colors, spacing and icons | [Themes](sources/dolphin-theme.h) · [Stylesheet](sauvegarde/module/maquettes.qss) · [Icons](sauvegarde/DolphinColorIcons/) |
| Setup and restoration | [Installer](gerer.py) · [Build script](build.sh) |

Rebuild after editing C or C++ code. Check narrow windows, closing the last tab and restoring existing settings. Use sample folders for screenshots.

---

## Français

Dolphin Design personnalise le gestionnaire de fichiers de KDE. Les onglets partagent la barre de titre avec les commandes de fenêtre. Le chemin et la recherche disposent de leur propre ligne, au-dessus des actions sur les fichiers.

- Choisissez **Graphite**, **Ardoise** ou **Porcelaine** dans **Affichage → Thème**. Les [captures des thèmes](#themes) montrent les vues Grille et Liste.
- Déplacez les sections de la barre latérale à la souris. Dolphin mémorise leur ordre et leur état replié.
- Dépliez **Ce PC** pour accéder aux disques internes, aux emplacements réseau et aux périphériques amovibles. Un clic droit sur un lecteur permet de choisir son dossier de départ.
- Ouvrez **Aperçu** pour consulter une image ou un PDF. Sur un pavé tactile compatible, balayez horizontalement pour parcourir l’historique.

### Installation

La version 1.0.0 a été testée sur **Fedora Kinoite 45 x86_64**, avec KDE Plasma sous Wayland, Dolphin 26.12.0, Qt 6.12.1 et KIO 6.33.0.

1. Dans **Releases → v1.0.0 → Assets**, téléchargez **`dolphin-design-v1.0.0-linux-x86_64.tar.gz`** et extrayez le dossier complet.
2. Fermez Dolphin et ouvrez **Installer le design de Dolphin** dans le dossier extrait. KDE peut demander de confirmer l’exécution du lanceur.
3. Relancez Dolphin. Il s’ouvre sur le dossier personnel, avec la restauration des anciens onglets désactivée.

La commande équivalente est `python3 gerer.py install`, à lancer sans sudo depuis le dossier extrait. L’installateur vérifie les empreintes des fichiers système. Si elles diffèrent, consultez les [dépendances de compilation](#build-from-source). Après installation des dépendances, lancez `./build.sh` puis `python3 gerer.py install`.

Le lanceur charge deux modules avec `LD_PRELOAD`. Ils utilisent des interfaces internes de Dolphin. Après une mise à jour qui modifie les binaires, le lanceur démarre Dolphin sans ces modules. Vérifiez la compatibilité dans un profil de test avant de réinstaller.

### Désinstallation

Fermez Dolphin et lancez **Désinstaller le design de Dolphin** depuis le menu KDE ou exécutez `python3 gerer.py uninstall`. Le programme restaure les réglages gérés et signale les fichiers modifiés qu’il conserve. Les favoris, les préférences des lecteurs et les deux raccourcis restent disponibles pour une réinstallation.

---

### License · Licence

Project code, styles and icons · Code, styles et icônes du projet — [GPL-2.0-or-later](LICENSE).
Color schemes adapted from KDE Breeze · Palettes dérivées de KDE Breeze — [LGPL-2.0-or-later](LICENSE.Breeze). Credits are included in each color scheme.

Independent community project · Projet communautaire indépendant de KDE.

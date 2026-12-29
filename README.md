<p align="center">
  <strong>English</strong> &nbsp;·&nbsp; <a href="README.fr.md" lang="fr">Français</a>
</p>

<h1 align="center"><img src="docs/2.4.4/banner.svg" width="100%" alt="Dolphin Design 2.4.4 for KDE Plasma on Linux"></h1>

<p align="center">
  <strong>Four themes for Dolphin, the KDE file manager.</strong><br>
  Browse drives in This PC, organize tabs and preview files without leaving your folder.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.4.4"><strong>Download v2.4.4</strong></a> &nbsp;·&nbsp;
  <a href="#quick-start">Quick start</a> &nbsp;·&nbsp;
  <a href="#selecting-files">Selection</a> &nbsp;·&nbsp;
  <a href="#themes">Themes</a> &nbsp;·&nbsp;
  <a href="#build-from-source">Build</a> &nbsp;·&nbsp;
  <a href="#recovery">Recovery</a>
</p>

![Explorer 11 showing internal storage, network shares and a USB drive in This PC](docs/2.4.4/explorer-en.png)

<p align="center"><sub>Explorer 11 · This PC · All screenshots use sample folders and simulated drives.</sub></p>

## New in 2.4.4

**Start a selection beside any folder.** The margin before the icons in Details view now works even when a folder contains subfolders. Drag up or down to select rows. A click in that space leaves the folder closed. [See the gesture](#selecting-files).

| Changes since 2.3 | Try it |
| --- | --- |
| **Sidebar** | Drag a section title to move it. Click to fold it. Pull the divider toward the edge for an icon-only sidebar, then drag it back to restore the labels. |
| **This PC** | Hover over a drive to highlight it in both panes. Drive meters animate on entry. Capacity and file sizes use decimal units, with 1 TB equal to 1,000 GB. |
| **Motion** | Choose a speed for transitions across tabs, menus, search and previews. Turning off animations in KDE also disables these effects. |
| **Commands** | Open **⋯ → Tools → Open KDE Connect** when available. The command keeps out of the address bar, and the file context menu no longer repeats the main menu. |

## Quick start

| Choose a download | When to use it |
| --- | --- |
| [**Linux x86_64 kit**](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/dolphin-design-v2.4.4-linux-x86_64.tar.gz) | Built and tested on **Fedora Kinoite 45** with native **Dolphin 26.12.0**. Requires Python 3.11+ and the KDE runtime. |
| [**Source archive**](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/dolphin-design-v2.4.4-source.tar.gz) | For another native Linux setup, [build locally](#build-from-source) against its Qt and KDE libraries. Flatpak and Snap are outside the supported setup. |

### Try it first

Download the Linux kit and [SHA256SUMS](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/SHA256SUMS) to the same directory. Run the following there and check that the kit reports `OK`.

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

```bash
tar -xzf dolphin-design-v2.4.4-linux-x86_64.tar.gz
cd dolphin-design-2.4.4
python3 preview.py --explorer
```

This opens **This PC** and **Documents** with Explorer 11. Run `python3 preview.py` for Graphite, the default theme. Select `Welcome.txt` in the home tab and press <kbd>Space</kbd> to try Quick Look.

> [!WARNING]
> The temporary profile uses your account permissions and shows **real drives**. Changes outside the demo affect real files. Keep personal files out of the preview folder. It is normally deleted on exit, and a retained temporary folder may disappear on reboot.

### Install or update

Close all Dolphin windows. From the extracted kit or a completed build, run these commands **as your regular user**.

```bash
python3 installer.py install
python3 installer.py check
```

Reopen Dolphin from the KDE application menu. The installer adds a per-user launcher and menu entry, applies the palette and icons, and fills in missing layout defaults. It preserves your startup folder, tab restoration and close confirmation settings.

## Selecting files

Press <kbd>Ctrl</kbd> + <kbd>3</kbd> for **Details** view. In this example, the selection rectangle stays entirely in the margin and spans five folders and one file.

![Details view with six rows selected from the left margin and the action bar below](docs/2.4.4/details-en.png)

- **To select rows**, drag in the margin or in the space after the names. This works even on a selected row. You can still expand and collapse folders with <kbd>→</kbd> and <kbd>←</kbd> when folder expansion is enabled.
- **To move an item**, drag its icon or name. Select multiple items to reveal the bottom bar, where you can copy them, move them to Trash or clear the selection.

## Themes

Choose **View → Theme**. Explorer 11 keeps the tabs, address bar, search box and commands in place as you switch between folders and **This PC**. To use the shared layout in the other themes, enable **View → Dolphin Design settings… → Same toolbar in This PC and folders**.

| Graphite · Default | Slate · Blue gray | Porcelain · Light |
| :---: | :---: | :---: |
| [![Graphite with colored folders](docs/2.4.4/graphite-en.png)](docs/2.4.4/graphite-en.png) | [![Slate with the same folders](docs/2.4.4/slate-en.png)](docs/2.4.4/slate-en.png) | [![Porcelain with the same folders](docs/2.4.4/porcelain-en.png)](docs/2.4.4/porcelain-en.png) |

In **Dolphin Design settings…**, adjust toolbar density, row height and accent color. Choose **Fast**, **Balanced** (default), **Smooth** or **Slow motion ×3**. Clear **Interface animations** to disable transitions. JSON presets from 2.3 still work. Review the settings before applying and reopen Dolphin to load every change.

## Everyday shortcuts

| Action | How |
| --- | --- |
| Reorder the sidebar | Hold the left mouse button on a heading to lift its section. Drop it in place or press <kbd>Esc</kbd> to cancel. With the heading focused, use <kbd>Shift</kbd> + <kbd>↑</kbd> or <kbd>↓</kbd>. |
| Filter drives | Press <kbd>Ctrl</kbd> + <kbd>F</kbd> in **This PC** to search inside collapsed groups. Clear the filter to restore the previous layout. |
| Inspect a partition | Expand **Unmounted volumes**. Open a volume to see its details. Only **Mount** requests mounting. |
| Preview a local file | <kbd>Space</kbd> opens Quick Look for images, PDFs and the first 256 KiB of UTF-8 text or JSON. <kbd>Esc</kbd> closes it. <kbd>F11</kbd> toggles the separate preview panel. |
| Compare folders | <kbd>F3</kbd> toggles split view. Open **This PC** from a split and both folders stay in the previous tab. |
| Switch drive views | In **This PC**, press <kbd>Ctrl</kbd> + <kbd>1</kbd> for the grid or <kbd>Ctrl</kbd> + <kbd>3</kbd> for the list. Drive sorting is independent of folder sorting. |
| Organize tabs | Right-click a tab to pin it, create a group or arrange tabs by group. Bulk close commands in the design skip pinned tabs. |
| Color a folder | Select a local folder and choose **View → Folder color**. Confirm the target at the top of the menu. Use **Restore folder icon** to undo. |
| Narrow a search | Filter by type, date and size. Right-click selected results to copy paths, rename files or move them to the trash. Review the selection if results change. |

## Build from source

Use the [source archive](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.4.4/dolphin-design-v2.4.4-source.tar.gz) or a Git checkout. Run from the project root in an environment matching your desktop.

```bash
./build.sh
python3 preview.py
```

The script compiles both modules, runs CTest and stages a local kit in `resources/`. Installation is a [separate step](#install-or-update).

<details>
<summary><strong>Dependencies, package examples and test commands</strong></summary>

- Native Dolphin on Linux, Bash, Python 3.11+, CMake 3.20+, Make or equivalent, C11 and C++20 compilers.
- Qt 6.8+ development files for Core, Gui, Widgets, Xml, Pdf and PdfWidgets. KDE Frameworks 6 development files for KIO and Solid.
- KIO file search and WebDAV workers for integration tests, including your distribution’s KIO Extras package. The launcher and installer use `ldd`, `kreadconfig6` and `kwriteconfig6`. KDialog and FFprobe are optional.

| System | Example development packages |
| --- | --- |
| Fedora | `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel` |
| Debian 13 | `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev` |

Use `./build.sh -DDOLPHIN_SDK_ROOT=/path/to/sdk/usr` for extracted development files. Repeat the tests with `ctest --test-dir build --output-on-failure`.

**2.4.4 validation** — All 15 CTest suites passed on Fedora Kinoite 45 x86_64 with native Dolphin 26.12.0. Layout checks covered 51 cases at 100% and the same 51 at 150%. Selection tests covered folders containing subfolders with animations on and off. A test profile went through 2.4.3 → 2.4.4 → 2.4.3 → 2.4.4. The Debian package list is a build reference. This release has not been validated on a full Debian desktop.

</details>

## Recovery

Close Dolphin before changing modes. Run one command from the kit, then reopen Dolphin.

| Goal | Command |
| --- | --- |
| Restore the native interface and keep the design available | `python3 installer.py safe` |
| Check compatibility and reactivate the design | `python3 installer.py enable` |
| Verify the installed modules | `python3 installer.py check` |
| Remove the design | `python3 installer.py uninstall` |

The KDE application menu also offers **Dolphin — Safe Mode** and **Re-enable Dolphin Design**. Safe mode survives restarts and upgrades. It restores managed preferences, including the original palette and icons.

<details>
<summary><strong>How the launcher checks compatibility</strong></summary>

The per-user launcher at `~/.local/bin/dolphin` loads two modules via `LD_PRELOAD` for Dolphin. They rely on private interfaces. The system executable remains at `/usr/bin/dolphin`. The launcher verifies module hashes and the Dolphin release series, checks dependencies and repeats an offscreen startup test after relevant changes. A startup check cannot cover every interaction.

If validation fails, Dolphin starts without the modules. Configured colors and icons may remain. Use safe mode to restore those too. Rebuild and reinstall after a Dolphin series change. For the optional Union style, test with `QT_STYLE_OVERRIDE=Union python3 installer.py check`.

</details>

<details>
<summary><strong>Local data, sharing presets and clearing history</strong></summary>

A shared JSON preset contains display choices and feature switches. It excludes recent paths, folder colors, tab groups and favorites. Default XDG locations are shown below.

| Location | Content |
| --- | --- |
| `~/.config/dolphin-design.json` | Design preferences. |
| `~/.config/dolphin-folder-colors.json` | Local paths and colors. Moving a folder can break the association. |
| `~/.config/dolphin-{favorites,drives,sections}.ini` | Favorites, drive preferences and sidebar sections in separate files. |
| `~/.local/state/dolphin-design/tabs.ini` | Up to 15 recent local paths in plain text, pins and group names. Restoring groups depends on Dolphin reopening the same tabs in order. |
| `~/.local/state/dolphin-design/` | Installation record, transaction journal and conflict archives in `backups/`. |
| `~/.local/share/dolphin-design-kit/` | Local copy of the kit. |

Right-click a tab and choose **Recent folders → Clear folder history**. Disable **Recent folders** in settings to prevent new entries. KDE maintains its own history separately. Uninstalling keeps the kit, preferences, history and shortcuts for installation and removal.

The design follows your session language. Set `DOLPHIN_DESIGN_LANGUAGE=en` or `fr` to override it. Native Dolphin translations use KDE language packs.

</details>

---

**Dolphin Design** is an independent community project. Code, styles and project icons are licensed under [GPL-2.0-or-later](LICENSE). Color schemes adapted from KDE Breeze use [LGPL-2.0-or-later](LICENSE.Breeze). Each scheme includes its credits.

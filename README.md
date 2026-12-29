<p align="center">
  <strong>English</strong> &nbsp;·&nbsp; <a href="README.fr.md" lang="fr">Français</a>
</p>

<h1 align="center"><img src="docs/2.6/banner.svg" width="100%" alt="Dolphin Design 2.6.0 for KDE Plasma on Linux"></h1>

<p align="center">
  <strong>Four themes for Dolphin, the KDE file manager.</strong><br>
  Preview a theme, save your setup and switch back to native Dolphin from one window.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.6.0"><strong>Download 2.6.0</strong></a> &nbsp;·&nbsp;
  <a href="#quick-start">Quick start</a> &nbsp;·&nbsp;
  <a href="#the-manager">Manager</a> &nbsp;·&nbsp;
  <a href="#themes">Themes</a> &nbsp;·&nbsp;
  <a href="#build-from-source">Build</a> &nbsp;·&nbsp;
  <a href="#recovery">Recovery</a>
</p>

![Dolphin Design Home with the Explorer 11 preview, four theme choices and a local restore point](docs/2.6/manager-en.png)

<p align="center"><sub>Home · Explorer 11 active · Screenshots use a demo profile with sample folders, drives and backups.</sub></p>

## Quick start

Use a regular account in **KDE Plasma 6** with your distribution’s native Dolphin, Python 3.11 or later and Qt 6 Widgets. The manager checks the session, architecture, libraries and Dolphin release series before installing. Flatpak and Snap builds of Dolphin are unsupported.

| Choose a download | What to do |
| --- | --- |
| [Fedora 45 kit · x86_64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.6.0/dolphin-design-2.6.0-fedora45-x86_64.tar.gz) | Built and tested on Fedora Kinoite 45 with Dolphin 26.12. Extract it and open the manager. |
| [Source archive · local build](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.6.0/dolphin-design-2.6.0-source.tar.gz) | For another architecture, Dolphin series or library combination, [build locally](#build-from-source). |
| [SHA-256 checksums](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.6.0/SHA256SUMS) | Save the file next to the download and run `sha256sum --check --ignore-missing SHA256SUMS` before extracting. Check that the selected archive passes. |

### Install or update

From the extracted kit, open **install.desktop** or run the following command without `sudo`.

```bash
python3 installer.py gui
```

1. **Check compatibility.** Open **Maintenance → Analyze**. If the modules do not match, build the sources on the target system. The manager can suggest packages but never installs system dependencies.
2. **Finish file transfers** and close Dolphin windows. KDE’s background file manager service can stay running.
3. **First install** — Choose a theme on **Home** and click **Install**. **Upgrading** — Open the new kit and choose **Updates → Local kit → Apply**. An intact previous design gets a restore point.
4. Launch Dolphin from the KDE applications menu. Look for **Dolphin Design** in the same menu to change the theme or restore a backup.

<details>
<summary><strong>Try a temporary profile before installing</strong></summary>

```bash
python3 preview.py --explorer
```

This opens **This PC** and **Documents** in Explorer 11. Run `python3 preview.py` for Graphite, the default theme. Select `Welcome.txt` in the home tab and press <kbd>Space</kbd> for Quick Look.

> [!WARNING]
> The demo shows **real drives** and has your account’s file permissions. Changes outside the demo affect real files. Keep personal files out of the temporary folder. It is normally deleted on exit and may disappear on reboot.

</details>

<details>
<summary><strong>Install from a terminal</strong></summary>

```bash
python3 installer.py diagnose
python3 installer.py install
python3 installer.py check
```

On first installation, pass `--theme graphite`, `--theme slate`, `--theme porcelain` or `--theme explorer` to `install`. The installer adds a per-user launcher, menu entry, palette and icons. It keeps your startup folder, tab restoration and close confirmation settings.

</details>

## The manager

Press <kbd>Alt</kbd> + <kbd>1</kbd> for **Home**. Select a theme to preview it, then choose **Apply theme**. The manager can follow the selected palette or keep Graphite.

| Updates · Alt + 2 | Backups · Alt + 3 | Maintenance · Alt + 4 |
| :---: | :---: | :---: |
| [![Stable and beta channels with English release notes](docs/2.6/updates-en.png)](docs/2.6/updates-en.png) | [![Two local backups with the Studio copy pinned](docs/2.6/backups-en.png)](docs/2.6/backups-en.png) | [![Installation checks, repair and return to native Dolphin](docs/2.6/maintenance-en.png)](docs/2.6/maintenance-en.png) |
| Check GitHub on demand. Read release notes in English or French. | Name a copy and pin it to keep it outside the retention limit. | Check the modules, preview a local diagnostic report or repair the design. |

**Updates only run when requested.** Choose stable or beta and select **Check now**. The manager verifies the confirmed GitHub asset’s size, SHA-256 digest and archive layout. If no matching kit is available, use the source archive. Installation, updates and restoring a version require a confirmed Plasma 6 session.

## Themes

![Explorer 11 showing internal storage, network shares and a USB drive in This PC](docs/2.4.4/explorer-en.png)

<p align="center"><sub>Explorer 11 · This PC · Hover over a drive to highlight it in both panes.</sub></p>

Choose **View → Theme**. Explorer 11 keeps the tabs, address bar, search box and commands in place as you switch between folders and **This PC**. To use the shared layout in the other themes, enable **View → Dolphin Design settings… → Same toolbar in This PC and folders**.

| Graphite · Default | Slate · Blue gray | Porcelain · Light |
| :---: | :---: | :---: |
| [![Graphite with colored folders](docs/2.4.4/graphite-en.png)](docs/2.4.4/graphite-en.png) | [![Slate with the same folders](docs/2.4.4/slate-en.png)](docs/2.4.4/slate-en.png) | [![Porcelain with the same folders](docs/2.4.4/porcelain-en.png)](docs/2.4.4/porcelain-en.png) |

In **Dolphin Design settings…**, adjust toolbar density, row height and accent color. Choose **Fast**, **Balanced** (default), **Smooth** or **Slow motion ×3**. Clear **Interface animations** to disable transitions. JSON presets from 2.3 still work. Review the settings before applying and reopen Dolphin to load every change.

## Selecting files

Press <kbd>Ctrl</kbd> + <kbd>3</kbd> for **Details** view. In this example, the selection rectangle stays entirely in the margin and spans five folders and one file.

![Details view with six rows selected from the left margin and the action bar below](docs/2.4.4/details-en.png)

- **To select rows**, drag in the margin or in the space after the names. This works even on a selected row. You can still expand and collapse folders with <kbd>→</kbd> and <kbd>←</kbd> when folder expansion is enabled.
- **To move an item**, drag its icon or name. Select multiple items to reveal the bottom bar, where you can copy them, move them to Trash or clear the selection.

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

Use the source archive or a Git checkout. Run from the project root in an environment matching your desktop.

```bash
./build.sh
python3 preview.py
```

The script compiles the Qt manager and both modules, runs CTest and stages a local kit in `resources/`. Installation is a [separate step](#install-or-update).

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

**Local validation** — 15 CTest suites passed, including 58 Python tests, on Fedora Kinoite 45, x86_64, Plasma 6 and native Dolphin 26.12. Other distribution names were simulated in detection tests. Each configuration requires a local compatibility check.

</details>

## Recovery

- **Restore a backup** — Open **Backups**, find the copy and click **Restore**. The manager checks the files and restores the design and its preferences. The current manager stays installed.
- **Return to the original interface** — In **Maintenance**, choose **Use native Dolphin**. Choose **Enable design** to bring your theme back.
- **Uninstall** — **Uninstall design** keeps the manager and backups. **Remove everything** also deletes pinned copies and requires typing `SUPPRIMER`.

> [!IMPORTANT]
> Design backups can contain paths to favorites and customized folders. Keep them private. They do not cover documents. The manager keeps three recent copies by default, plus any pinned copies. You can choose one, three or five recent copies.

<details>
<summary><strong>Recovery and maintenance commands</strong></summary>

Close Dolphin before changing modes. Run one command from the kit, then reopen Dolphin.

| Goal | Command |
| --- | --- |
| Restore the native interface and keep the design available | `python3 installer.py safe` |
| Check compatibility and reactivate the design | `python3 installer.py enable` |
| Verify the installed modules | `python3 installer.py check` |
| Restore the verified previous version | `python3 installer.py rollback` |
| Remove the design | `python3 installer.py uninstall` |
| Create a pinned copy | `python3 installer.py backup --name "Baseline" --pinned` |
| Find backup IDs | `python3 installer.py diagnose` |
| Verify and restore a copy | `python3 installer.py restore --id ID` |
| Check and repair from the matching kit | `python3 installer.py audit` then `python3 installer.py repair` |

The separate `rollback` command uses a module copy saved on a compatible upgrade. Rollback verifies the files and startup, keeps the manager and preferences, and consumes this backup. Native mode restores managed settings while keeping the design installed. After an interrupted operation choose **Recover** or run `python3 installer.py recover`. The local kit and manager remain available after removal.

</details>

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
| `~/.local/state/dolphin-design/snapshots/` | Versioned design files and preferences. |
| `~/.local/share/dolphin-design-kit/` | Local copy of the kit. |

Right-click a tab and choose **Recent folders → Clear folder history**. Disable **Recent folders** in settings to prevent new entries. KDE maintains its own history separately. Uninstalling keeps the kit, preferences, history and the manager shortcut.

The design follows your session language. Set `DOLPHIN_DESIGN_LANGUAGE=en` or `fr` to override it. Native Dolphin translations use KDE language packs.

</details>

---

**Dolphin Design** is an independent community project. Code, styles and project icons are licensed under [GPL-2.0-or-later](LICENSE). Color schemes adapted from KDE Breeze use [LGPL-2.0-or-later](LICENSE.Breeze). Each scheme includes its credits.

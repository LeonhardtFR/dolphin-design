<p align="center">
  <strong>English</strong> &nbsp;·&nbsp; <a href="README.fr.md" lang="fr">Français</a>
</p>

<h1 align="center"><img src="docs/2.9.3/banner.svg" width="100%" alt="Dolphin Design 2.9.3 for KDE Plasma on Linux"></h1>

<p align="center">
  <strong>Four themes for Dolphin, the KDE file manager.</strong><br>
  Customize your toolbar, animations and colors right inside Dolphin.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.9.3"><strong>Release 2.9.3</strong></a> &nbsp;·&nbsp;
  <a href="#quick-start">Quick start</a> &nbsp;·&nbsp;
  <a href="#design">Design</a> &nbsp;·&nbsp;
  <a href="#the-manager">Manager</a> &nbsp;·&nbsp;
  <a href="#themes">Themes</a> &nbsp;·&nbsp;
  <a href="#build-from-source">Build</a> &nbsp;·&nbsp;
  <a href="#recovery">Recovery</a>
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-kde.desktop"><strong>Download the KDE Plasma 6 installer (.desktop)</strong></a> &nbsp;·&nbsp; <a href="#quick-start">Verify and install</a>
</p>

## What’s new in 2.9.3

Open **Design** next to **View** to try all four themes. The eight sections now share a set of matching icons. The sidebar switches to a compact layout in narrow windows.

[![Appearance and accent colors in Explorer 11](docs/2.9.3/appearance-en.png)](docs/2.9.3/appearance-en.png)

<p align="center"><sub>Screenshots use sample files, drives and backups.</sub></p>

- **Find a setting.** Press <kbd>Ctrl</kbd> + <kbd>F</kbd> in Design. Search works with or without accents.
- **Compare before saving.** Try an accent color and choose **View window**. Use the two arrows to undo and redo a change. Select **Save** to keep your changes or **Cancel** to discard them.
- **Navigate faster.** Hover over a tab to preview it. Right-click **Back** or **Forward** for history. In Trash, check the summary before confirming a restore. If nothing is selected, the restore action applies to all listed items.

**Already installed?** Open **Dolphin Design → Updates → Check now**. Finish file transfers and close Dolphin before applying the update.

## Quick start

**[Download the KDE Plasma 6 installer (.desktop)](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-kde.desktop)** &nbsp;·&nbsp; [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-kde.desktop.sig) &nbsp;·&nbsp; [Public key](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/release.pub) &nbsp;·&nbsp; [All 2.9.3 downloads](https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.9.3)

**One launcher for Linux distributions running KDE Plasma 6.** Download `dolphin-design-2.9.3-kde.desktop` regardless of your distribution. It checks the session, Dolphin, CPU architecture and libraries offline.

- **If the binaries are compatible**, the manager opens directly. The bundled kit was built on Fedora Kinoite 45 x86_64 with Dolphin 26.12.
- **If a local build is needed**, including on ARM64, the launcher uses the bundled sources. You’ll need the [development tools](#build-from-source). Building and testing takes a few minutes. The launcher installs no system packages.
- **Requirements** · Native Dolphin, Python 3.11+ with `tarfile.data_filter`, OpenSSL 3+, Qt 6 and the KDE tools. The installer blocks non-Plasma 6 sessions and Flatpak or Snap builds of Dolphin. Local compatibility checks must pass before installation.

### Install or update

1. **Save the `.desktop` file** to a local folder. Verify its signature before opening it using the commands below. The file includes the kit and source code. There is no need to extract anything or use `sudo`.
2. **Double-click the file in Dolphin.** If KDE shows these prompts, choose **Launch**, check that the program is **Install Dolphin Design**, then click **Continue**.
3. **Finish transfers and close all Dolphin windows.** If the manager says **Dolphin is open**, click that row to finish the checks. Installation applies only to your account and waits for your confirmation.

| 1 · Launch | 2 · Continue |
| :---: | :---: |
| [![Dolphin offers to open or launch the desktop entry](docs/2.9.3/choose-en.png)](docs/2.9.3/choose-en.png) | [![KDE asks for confirmation before starting Install Dolphin Design](docs/2.9.3/trust-en.png)](docs/2.9.3/trust-en.png) |

KDE may modify the file when you mark it as trusted. Keep an untouched copy if you want to verify it again. The repository’s `install.desktop` needs the other project files alongside it.

<details>
<summary><strong>The manager says Dolphin is open</strong></summary>

[![The manager offers to finish checks once Dolphin is closed](docs/2.9.3/open-en.png)](docs/2.9.3/open-en.png)

</details>

[![Dolphin Design 2.9.3 on first launch with four themes, compatibility checks and the Install button](docs/2.9.3/start-en.png)](docs/2.9.3/start-en.png)

<p align="center"><sub>First launch · Graphite selected · Compatibility checks passed</sub></p>

| First installation | Upgrading from an earlier version |
| --- | --- |
| On **Home**, select a theme and choose **Install**. Pick an update mode and confirm. | In the new manager, select **Updates → Local kit → Apply**. The manager preserves your settings and backs up the current design if its files are intact. |

Updates are **Manual** by default. To check the result, reopen Dolphin from the KDE application menu. Launch **Dolphin Design** to switch themes, change the update schedule or [restore a backup](#recovery).

<details>
<summary><strong>Verify the .desktop signature before opening it</strong></summary>

[KDE launcher checksums](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/SHA256SUMS)

Save the launcher, signature and public key in one folder. Run these commands there to check the key fingerprint and verify the launcher signature.

```bash
kit=dolphin-design-2.9.3-kde.desktop
echo '367d786e962449360dbf53e4c7dfe44ee4dfef0ef9d4a14273987b5216c09fc5  release.pub' | sha256sum --check - &&
openssl pkeyutl -verify -rawin -pubin -inkey release.pub -sigfile "$kit.sig" -in "$kit"
```

Stop if verification fails. To verify either archive, use the same OpenSSL command with the archive name and its matching signature.

</details>

<details>
<summary><strong>Other downloads · .run, Linux kits and sources</strong></summary>

| File | When to use it |
| --- | --- |
| [Fedora 45 x86_64 launcher](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.desktop) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.desktop.sig) | Identical copy of the KDE launcher for Fedora-specific links. |
| [Terminal option · .run](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.run) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.run.sig) | If KDE cannot launch the `.desktop` file, set `kit` to the `.run` filename in the verification commands above. After verifying it, run `python3 -I "$kit" --check && python3 -I "$kit"`. |
| [2.9.3 source code](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-source.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-source.tar.gz.sig) | For another distribution, architecture or Dolphin series, [build locally](#build-from-source). |
| [Fedora 45 archive](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.tar.gz.sig) | To inspect the files or use the terminal, extract the verified kit and run `python3 installer.py gui`. |
| [Linux x86_64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-x86_64.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-x86_64.tar.gz.sig) | Fedora kit with source fallback. The manager checks local libraries and builds from source when needed. |
| [Linux aarch64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-aarch64.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-aarch64.tar.gz.sig) | Signed sources for ARM64. Building on the target machine requires the development tools. |
| [SHA-256 checksums](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/SHA256SUMS) | Save the file next to the downloads and run `sha256sum --check --ignore-missing SHA256SUMS`. Check that the output includes the expected file. |

Extract the verified kit before running the following commands. For a source archive, [build it](#build-from-source) before opening the manager.

</details>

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
python3 installer.py install --updates manual
python3 installer.py check
```

Use `--updates notify --frequency daily` for daily notifications or `--updates auto --frequency weekly` for weekly automatic installations. Use `python3 installer.py preferences --updates manual` to stop scheduled checks.

On first installation, pass `--theme graphite`, `--theme slate`, `--theme porcelain` or `--theme explorer` to `install`. The installer adds a per-user launcher, menu entry, palette and icons. It preserves Dolphin’s native startup folder, tab restoration and close confirmation settings.

</details>

## The manager

![Dolphin Design Home with the Explorer 11 preview, four theme choices and a local restore point](docs/2.9.3/manager-en.png)

<p align="center"><sub>Manager home · Explorer 11 active · Demo profile</sub></p>

Press <kbd>Alt</kbd> + <kbd>1</kbd> for **Home**. Select a theme to preview it, then choose **Apply theme**. The manager can follow the selected palette or keep Graphite.

| Updates · Alt + 2 | Backups · Alt + 3 | Maintenance · Alt + 4 |
| :---: | :---: | :---: |
| [![Manual updates on the stable channel with English release notes](docs/2.9.3/updates-en.png)](docs/2.9.3/updates-en.png) | [![Two local backups with the Studio copy pinned](docs/2.9.3/backups-en.png)](docs/2.9.3/backups-en.png) | [![Installation checks, repair and return to native Dolphin](docs/2.9.3/maintenance-en.png)](docs/2.9.3/maintenance-en.png) |
| Choose an update mode and read release notes in English or French. | Name a copy and pin it to keep it outside the retention limit. | Check the modules, preview a local diagnostic report or repair the design. |

### Choose how to update

During installation or in **Updates → Preferences**, select a stable or beta channel and an update mode.

| Manual · default | Check and notify | Install automatically |
| :---: | :---: | :---: |
| [![Manual installation on the stable channel](docs/2.9.3/install-en.png)](docs/2.9.3/install-en.png) | [![Daily notifications in Plasma](docs/2.9.3/notify-en.png)](docs/2.9.3/notify-en.png) | [![Weekly automatic installation](docs/2.9.3/auto-en.png)](docs/2.9.3/auto-en.png) |
| No background task. Select **Check now** to contact GitHub. | Plasma notifies you when a release is available. You choose when to install it. | The manager waits for Dolphin to close, verifies the kit, backs up the design and installs the update. |

Both scheduled modes support **daily** and **weekly** checks and require `notify-send` or KDialog. The first check runs shortly after you opt in or log into Plasma. A failed check may retry after one hour. If you are signed out, the next check waits until you sign in. Switching to manual removes the autostart entry. Restoring a backup or uninstalling the design resets updates to manual.

If the startup test fails, the manager restores the previous installation. It checks the kit size, SHA-256 digest, Ed25519 signature and archive layout. Installation from GitHub requires OpenSSL 3+ and a Python version with `tarfile.data_filter`. Read release notes directly in English or French without the raw Markdown links.

**Updates on other KDE Plasma 6 distributions**

1. The manager looks for a signed kit matching the distribution, version and CPU architecture. It then tries a Linux kit for that architecture, followed by signed source code. For ARM64, the Linux archive contains source code only.
2. Once Dolphin closes, the kit checks the libraries, Dolphin series, module startup and manager. When required, a local build and tests run before backup and installation, including in automatic mode. Damaged files are rejected.
3. For missing tools, see **Updates** and [Build from source](#build-from-source). Install the appropriate dependencies for your distribution and select **Check now** again. The manager leaves system packages untouched. Incompatibility or a failed test stops the update.

If your manager only offers a GitHub link, select the stable channel and check again. If no kit matches, download the [signed sources](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-source.tar.gz) and follow the [build instructions](#build-from-source).

Right-clicking the folder background opens a menu without the color strip. Use **View → Folder color** or right-click a folder icon if the KDE plugin is enabled.

## Design

In **Toolbar**, check the commands you want and drag them into place. Open **Animations** and press ▶ to try each of the eight effects. The durations reflect your KDE Plasma animation speed.

| Customization | Toolbar | Animations |
| :---: | :---: | :---: |
| [![Customization](docs/2.9.3/customize-en.png)](docs/2.9.3/customize-en.png) | [![Toolbar](docs/2.9.3/toolbar-en.png)](docs/2.9.3/toolbar-en.png) | [![Animations](docs/2.9.3/motion-en.png)](docs/2.9.3/motion-en.png) |

Use **Profiles** to share settings without personal paths. Choose **About → Open manager** for updates and backups.

| Features | Profiles | About |
| :---: | :---: | :---: |
| [![Features](docs/2.9.3/features-en.png)](docs/2.9.3/features-en.png) | [![Profiles](docs/2.9.3/profiles-en.png)](docs/2.9.3/profiles-en.png) | [![About](docs/2.9.3/about-en.png)](docs/2.9.3/about-en.png) |

<details>
<summary>Compare the other three themes in Appearance</summary>

| Graphite | Slate | Porcelain |
| :---: | :---: | :---: |
| [![Graphite](docs/2.9.3/appearance-graphite-en.png)](docs/2.9.3/appearance-graphite-en.png) | [![Slate](docs/2.9.3/appearance-slate-en.png)](docs/2.9.3/appearance-slate-en.png) | [![Porcelain](docs/2.9.3/appearance-porcelain-en.png)](docs/2.9.3/appearance-porcelain-en.png) |

</details>


## Themes

Compare **Manage drives** across the four themes. Click any screenshot for a larger view.

| Graphite · default | Explorer 11 |
| :---: | :---: |
| [![Manage drives in Graphite](docs/2.9.3/graphite-en.png)](docs/2.9.3/graphite-en.png) | [![Manage drives in Explorer 11](docs/2.9.3/explorer-en.png)](docs/2.9.3/explorer-en.png) |
| **Slate** | **Porcelain** |
| [![Manage drives in Slate](docs/2.9.3/slate-en.png)](docs/2.9.3/slate-en.png) | [![Manage drives in Porcelain](docs/2.9.3/porcelain-en.png)](docs/2.9.3/porcelain-en.png) |

Choose a theme in **Design → Appearance**. Explorer 11 keeps tabs, the address bar, search and commands in place as you switch between folders and **This PC**. To use the same layout in the other themes, turn on **Design → General → Unified toolbar**.

Open **Customization** to adjust toolbar density, row height and corner radius. Change the accent color in **Appearance**. Use **Animations** to set the speed or turn transitions off. JSON profiles from 2.3 still work.

### Choosing the startup folder

Go to **Design → General → On startup** and select **This PC** (default), **Home**, **Follow Dolphin** or **Choose a folder…**. Select **Save**. The choice applies the next time you launch Dolphin without a destination or click **Open Dolphin** in the manager. Links to files and folders take priority.

If the folder is unavailable, Dolphin opens **This PC** and keeps your choice for the next launch. Local backups include this preference. Shared JSON presets exclude it.

| Startup folder preferences | Documents in Icons view |
| :---: | :---: |
| [![Startup folder preferences](docs/2.9.3/startup-en.png)](docs/2.9.3/startup-en.png) | [![Documents in Icons view](docs/2.9.3/documents-en.png)](docs/2.9.3/documents-en.png) |

### Manage drives

In **This PC**, click a connected drive to open it. Right-click it and choose **Hide drive** to remove it from the overview and sidebar. The system drive stays visible. Click **Undo** immediately after hiding a drive or choose **Manage drives → Show again** later. **Show all** clears all manual choices.

- Unplugged USB drives and phones reported offline by KDE Connect disappear by default and return on reconnection. Saved network shares remain available.
- **Recently disconnected** keeps up to five entries in memory for 24 hours or until the window closes, whichever comes first. Turn off **Hide disconnected drives** to see those entries in gray.
- Manual choices are stored locally for identifiable drives. If a device lacks a stable ID, hiding it lasts until it disconnects. Hiding a drive leaves files, mounts and KDE Connect pairings intact.

Starting in 2.8.1, hiding a USB drive depends on both the volume and the hardware. This lets you hide individual copies of a cloned volume on identifiable devices. If you hid a USB drive in 2.8.0, hide it again to confirm your choice for that device.

In all four themes, close **Manage drives** with the close button, the toolbar button or <kbd>Esc</kbd>. The cards move back into place as the panel slides away. In a narrow window, you can also click outside the panel to close it. The transition follows your Dolphin Design speed setting and respects disabled animations in Plasma.

| This PC with the panel closed | Panel in a narrow window |
| :---: | :---: |
| [![This PC with the panel closed](docs/2.9.3/overview-en.png)](docs/2.9.3/overview-en.png) | [![Panel in a narrow window](docs/2.9.3/compact-en.png)](docs/2.9.3/compact-en.png) |

**File sizes.** In **Details** view, Dolphin Design picks a unit for each file automatically (B, KB, MB, GB, TB). To display the whole column in KB, open **Design → General → File sizes**, select **Always in KB** and save.

| Automatic · default | Always in KB |
| :---: | :---: |
| [![Automatic · default](docs/2.9.3/automatic-en.png)](docs/2.9.3/automatic-en.png) | [![Always in KB](docs/2.9.3/kilobytes-en.png)](docs/2.9.3/kilobytes-en.png) |

Automatic uses decimal units (1 KB = 1,000 bytes). **Always in KB** rounds up to whole 1,024-byte blocks. Empty files show 0 KB. Sorting uses exact sizes and folders keep their item counts.

## Selecting files

Press <kbd>Ctrl</kbd> + <kbd>3</kbd> for **Details**. Drag in the margin to the left of the icons or press <kbd>Ctrl</kbd> + <kbd>A</kbd> to select all.

- **To select rows**, drag in the margin or in the space after the names. This works even on a selected row. You can still expand and collapse folders with <kbd>→</kbd> and <kbd>←</kbd> when folder expansion is enabled.
- **To move an item**, drag its icon or name. Use the floating toolbar to copy selected items, move them to Trash or clear the selection. Its counter shortens in narrow panes.

| Multiple selection | Send to |
| :---: | :---: |
| Select a second item and the toolbar appears over the file list. It follows the active pane without shifting files or reserving a strip at the bottom. | Folder names now have space before the submenu arrow. This keeps long names readable as you browse destinations under **Home Folder**. |

## Everyday shortcuts

| Context menu | Tabs and workspaces | Quick Look |
| :---: | :---: | :---: |
| Right-click for common actions. **Shift+F10** opens the full KDE menu. | Right-click a tab to pin it, group it or save a workspace. | Select a local file and press **Space**. Use **←** and **→** to browse the list. |

To switch back, turn on **Features → Classic KDE menus** in the design settings. Drag over a folder to preview the destination. Hold **Ctrl** to copy or **Shift** to move.

Opening a workspace adds its tabs to your current ones. Workspaces save up to 64 local folders, including This PC. They exclude remote URLs and searches. The private file `$XDG_STATE_HOME/dolphin-design/workspaces.json` contains folder paths and is separate from exported design presets.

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

The script compiles the Qt manager and both modules, runs CTest and stages a local kit in `resources/`. Close the preview and run `python3 installer.py gui` to open the manager you built.

<details>
<summary><strong>Dependencies, package examples and test commands</strong></summary>

- Native Dolphin on Linux, Bash, Python 3.11+, CMake 3.20+, Make or Ninja, C11 and C++20 compilers.
- Qt 6.8+ development files for Core, Gui, Widgets, Xml, Pdf and PdfWidgets. KDE Frameworks 6 development files for KIO and Solid.
- KIO file search and WebDAV workers for integration tests, including your distribution’s KIO Extras package. The launcher and installer use `ldd`, `kreadconfig6` and `kwriteconfig6`. KDialog and FFprobe are optional.

| System | Example development packages |
| --- | --- |
| Fedora | `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel` |
| Debian 13 | `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev` |

Use `./build.sh -DDOLPHIN_SDK_ROOT=/path/to/sdk/usr` for extracted development files. Repeat the tests with `ctest --test-dir build --output-on-failure`.

**Local validation** · 19 CTest suites passed, including 93 Python tests, on Fedora Kinoite 45, x86_64, Plasma 6 and native Dolphin 26.12. The source fallback was tested on this machine. Detection of other distributions and CPU architectures was simulated. Each configuration requires a local compatibility check.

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
| `~/.config/autostart/dolphin-design-updates.desktop` | Only present when scheduled checks are enabled. |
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

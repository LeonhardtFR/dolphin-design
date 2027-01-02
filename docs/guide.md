[← Dolphin Design](../README.md) · **English** · [Français](guide.fr.md)

# Install and maintain Dolphin Design 2.13.5

[Verify](#verify-the-installer) · [Requirements](#requirements) · [Install](#installation) · [Update](#updates) · [Build](#build-from-source) · [Restore](#recovery) · [Troubleshoot](#troubleshooting) · [Local data](#local-data)

## Verify the installer

Save these three files in the same local folder. **Verify the launcher before opening it.** KDE can change a launcher when you mark it as trusted.

| Download | Purpose |
| --- | --- |
| [dolphin-design-2.13.5-kde.desktop](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-kde.desktop) | Standalone KDE launcher with the kit and source code |
| [dolphin-design-2.13.5-kde.desktop.sig](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-kde.desktop.sig) | Detached Ed25519 signature |
| [release.pub](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/release.pub) | Project public key |

Open a terminal in that folder. The first check compares the key file with the project's published SHA-256 fingerprint. The second verifies the launcher signature. If you already have a trusted copy of the key, use it.

```bash
kit=dolphin-design-2.13.5-kde.desktop
echo '367d786e962449360dbf53e4c7dfe44ee4dfef0ef9d4a14273987b5216c09fc5  release.pub' | sha256sum --check - &&
openssl pkeyutl -verify -rawin -pubin -inkey release.pub -sigfile "$kit.sig" -in "$kit"
```

**Stop if either check fails.** Download a fresh copy from [the release](https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.13.5). For another signed file, change the value of `kit` to its exact filename and use the matching `.sig`.

## Requirements

- Linux with an active **KDE Plasma 6** session and your distribution's **native Dolphin**. Run as your regular user. The installer blocks root, Flatpak and Snap environments.
- Python 3.11 or newer with `tarfile.data_filter`, OpenSSL 3 or newer, Qt 6 Widgets and the Qt platform plugin for Wayland or X11.
- `ldd`, `kreadconfig6` and `kwriteconfig6`. Install missing dependencies through your distribution's package manager.

The launcher checks compatibility offline. The included binaries target Fedora Kinoite 45 on x86_64 with Dolphin 26.12. On other systems, including ARM64, the launcher can [build and test the bundled sources](#build-from-source) if needed. Installation depends on local checks passing. The launcher installs no system packages.

## Installation

1. Double-click the verified `.desktop` in Dolphin. If prompted, select **Launch**, check that the program is **Install Dolphin Design**, then select **Continue**.
2. Finish transfers and close all Dolphin windows. If the manager still shows **Dolphin is open**, click that row to repeat the checks.
3. For a first installation, select a theme on **Home**, click **Install**, choose an update mode and confirm. To apply a newer downloaded kit, use **Updates → Local kit → Apply**.
4. Reopen Dolphin from the Plasma application menu. Go to **Design → Appearance** for icons and themes. Open **Dolphin Design** from the application menu to manage updates and backups.

The single-file launcher extracts its own kit. The repository's `install.desktop` requires the rest of the project alongside it.

<details>
<summary>Install from a terminal</summary>

From an extracted, verified native kit or the project root after a successful build, run these commands as your regular user.

```bash
python3 installer.py diagnose
python3 installer.py install --updates manual
python3 installer.py check
```

New installations use **Onyx** by default. To choose a theme, add `--theme onyx`, `--theme graphite`, `--theme slate` or `--theme porcelain` to the command. Updates keep your current theme unless you specify a new one.

</details>

## Updates

Open **Dolphin Design → Updates**. Select **Check now** for an immediate check, or **Preferences** to choose a channel and schedule.

| Mode | What happens |
| --- | --- |
| **Manual** · default | The manager checks GitHub when you ask. No background task runs. |
| **Check and notify** | Plasma notifies you when a release is available. You choose when to install it. |
| **Install automatically** | The manager waits for Dolphin to close, verifies the kit and backs up the current design before updating. |

Scheduled checks run daily or weekly while signed in and require `notify-send` or KDialog. Choose **Stable** for regular releases or **Beta** to include prereleases. Switching to manual removes the update autostart entry.

The manager looks for a signed distribution kit, then a Linux archive for your CPU, then signed sources. It checks the archive size, SHA-256 digest, signature and contents. If compilation is required, the build and tests must succeed, even in automatic mode.

## Build from source

Use a checkout or download the [source archive](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-source.tar.gz) and its [signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-source.tar.gz.sig). [Verify](#verify-the-installer) the archive before extracting it. Build in an environment matching your desktop.

| Component | Required tools and development files |
| --- | --- |
| Toolchain | Bash, CMake 3.20+, CTest, Make or Ninja, `strip`, C11 and C++20 compilers |
| Qt 6.8+ | Core, DBus, Gui, Widgets, Xml, Pdf and PdfWidgets |
| KDE Frameworks 6 | KIO, CoreAddons, Bookmarks and Solid |
| Integration tests | KIO file search and WebDAV workers, including the relevant KIO Extras package |

From the project root, run `./build.sh`. This compiles the manager and both modules, runs CTest and prepares a local kit in `resources/`. Run `python3 installer.py gui` to open the manager. To repeat the tests, run `ctest --test-dir build --output-on-failure`.

<details>
<summary>Development package examples</summary>

- **Fedora** — `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel`
- **Debian 13** — `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev`

Package names vary by distribution. For extracted development files, use `./build.sh -DDOLPHIN_SDK_ROOT=/path/to/sdk/usr`.

</details>

> [!WARNING]
> To try a temporary profile before installing, run `python3 preview.py` for Onyx or `python3 preview.py --graphite` for Graphite. The preview can access **real drives and files** with your account's permissions. Keep personal files out of the temporary folder, which is normally deleted on exit.

## After a KDE update

Open **Dolphin Design → Maintenance → Compatibility** to check the Dolphin and Qt versions and the active widget style. The launcher can open native Dolphin while a repair is pending. [Diagnostics, native mode and local rebuilds](2.13.5/README.md)

## Recovery

Finish transfers and close Dolphin before making changes. Use the **Dolphin Design** manager from the application menu.

| Goal | Where to go |
| --- | --- |
| Keep a known working version | **Backups** → create a copy and pin it. The default limit of three recent copies excludes pinned copies. |
| Restore a saved version | **Backups → Restore** restores the design and its preferences. The current manager stays installed. |
| Switch temporarily to native Dolphin | **Maintenance → Use native Dolphin**. Choose **Enable design** to switch back. |
| Remove the design | **Maintenance → Uninstall design** keeps the manager and restore points. |
| Delete the manager and its data | **Remove everything** also deletes preferences and all backups, including pinned copies. It requires typing `SUPPRIMER`. |

**Back up your documents separately.** Restoring a backup, rolling back or uninstalling resets scheduled updates to manual.

<details>
<summary>Recovery from a terminal</summary>

In a terminal, open the local kit with `cd "${XDG_DATA_HOME:-$HOME/.local/share}/dolphin-design-kit"`. Choose the command for your situation.

| Goal | Command |
| --- | --- |
| Create a pinned copy | `python3 installer.py backup --name "Baseline" --pinned` |
| List backup IDs | `python3 installer.py diagnose` |
| Check a copy | `python3 installer.py verify-backup --id ID` |
| Restore that copy | `python3 installer.py restore --id ID` |
| Revert the last compatible upgrade | `python3 installer.py rollback` |
| Switch to native mode | `python3 installer.py safe` |
| Check and reactivate the design | `python3 installer.py enable` |
| Recover an interrupted operation | `python3 installer.py recover` |

Replace `ID` with the selected backup ID. The separate `rollback` command uses a one-time copy of the previous version and keeps the current preferences.

</details>

## Troubleshooting

- **Does a folder feel slow when it contains an old installer?** Once installation is complete, you can delete the downloaded `dolphin-design-…-kde.desktop` file. Your settings and backups stay in place.
- **The launcher opens as text or does nothing.** Save it locally and open it from Dolphin. Alternatively, download the [terminal installer](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-fedora45-x86_64.run) and its [signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-fedora45-x86_64.run.sig). [Verify it](#verify-the-installer) with `kit=dolphin-design-2.13.5-fedora45-x86_64.run`, then run `python3 -I "$kit" --check && python3 -I "$kit"` in the same terminal.
- **An older manager only offers a GitHub link.** Select the stable channel and try **Check now**. If the kit is still unavailable, open the verified KDE launcher and apply the local kit.
- **Dolphin lost the design after a system update.** The per-user launcher at `~/.local/bin/dolphin` uses `LD_PRELOAD` to load two modules that depend on Dolphin's private interfaces. If validation fails, it launches Dolphin without the modules. Switch to native mode to restore the palette and icons too. A new Dolphin series may require a local rebuild.
- **A file is damaged.** Check **Maintenance**. Run `python3 installer.py audit` from the local kit. Repair requires the kit matching the installed version.

## File collection

Press **Shift + Space** or right-click and choose **Add to collection**. Each window has its own temporary list. Clearing it leaves your files intact. In **Design → Toolbar**, change the shortcut, hide the collection when empty or disable it.

## Local data

Keep backups and diagnostic reports private. Review paths and identifying details before sharing an issue. Exported design presets exclude favorites, folder paths, folder colors and tab groups.

| Default location | Contents |
| --- | --- |
| `~/.config/dolphin-design.json` | Design settings and startup choice |
| `~/.config/dolphin-folder-colors.json` | Folder paths, colors and emblems. Moving a folder can break the association. |
| `~/.config/dolphin-{favorites,drives,sections}.ini` | Favorites, drive preferences and sidebar sections |
| `~/.local/state/dolphin-design/` | Installation record, tab history, workspaces and backups under `snapshots/` |
| `~/.local/share/dolphin-design-kit/` | Installed manager and local kit |

Right-click a tab and choose **Recent folders → Clear folder history** to clear the design's list. Disable **Recent folders** to stop new entries. KDE manages its own history separately.

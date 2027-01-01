<p align="center">
  <strong>English</strong> &nbsp;·&nbsp; <a href="README.fr.md" lang="fr">Français</a>
</p>

<h1 align="center"><img src="docs/2.12.1/banner.svg" width="100%" alt="Dolphin Design 2.12.1 for KDE Plasma on Linux"></h1>

<p align="center">
  <strong>Make Dolphin feel like yours.</strong><br>
  Four themes, three icon styles and transfer progress a click away in KDE’s file manager.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.12.1/dolphin-design-2.12.1-kde.desktop"><strong>↓ Download the universal KDE Plasma 6 launcher (.desktop)</strong></a> &nbsp;·&nbsp;
  <a href="docs/guide.md#verify-the-installer">Verify the signature</a> &nbsp;·&nbsp;
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.12.1">What’s new</a>
</p>

![Dolphin in Onyx with Fluent icons, color-coded folders and file type labels](docs/2.12.1/onyx-en.png)

<p align="center">
  <a href="#quick-start">Quick start</a> &nbsp;·&nbsp;
  <a href="#icons-and-folders">Icons and folders</a> &nbsp;·&nbsp;
  <a href="#one-path-two-window-sizes">Navigation</a> &nbsp;·&nbsp;
  <a href="#themes">Themes</a> &nbsp;·&nbsp;
  <a href="#transfers-and-drives">Transfers and drives</a> &nbsp;·&nbsp;
  <a href="docs/guide.md">Full guide</a>
</p>

**New in 2.12.1** · The offline launcher is down from about 44 MB to 4 MB. The address bar stays steady as you resize the window, and quick folder switches trigger fewer redraws. [See what changed](docs/2.12.1/README.md)

## Quick start

**Already using Dolphin Design?** Open **Dolphin Design → Updates → Check now**. Finish your transfers and close Dolphin before applying the update.

1. **Download** the [signed KDE launcher](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.12.1/dolphin-design-2.12.1-kde.desktop) and [verify it](docs/guide.md#verify-the-installer) before opening it.
2. **Double-click** the file in Dolphin. If KDE prompts you, choose **Launch** and then **Continue**. Finish any transfers and close Dolphin.
3. **Choose a theme** in the installer, click **Install** and select how you want updates. Reopen Dolphin and look for **Design** next to **View**.

**Want more control?** Open **Customize**. Choose **Simple** for everyday settings or **Advanced** to fine-tune animations, toolbars and transfers.

**Does a folder feel slow when it contains an old installer?** Once installation is complete, you can delete the downloaded `dolphin-design-…-kde.desktop` file. Your settings and backups stay in place.

<details>
<summary><strong>See the installer and check compatibility</strong></summary>

<p align="center">
  <a href="docs/2.12.1/start-en.png"><img src="docs/2.12.1/start-en.png" width="49%" alt="Installer with Onyx selected"></a>
  <a href="docs/2.12.1/customize-en.png"><img src="docs/2.12.1/customize-en.png" width="49%" alt="Theme, icon and startup settings"></a>
</p>

The same launcher checks your system offline and installs for your account. It needs **Plasma 6 and native Dolphin**. The bundled binaries target Fedora Kinoite 45 x86_64 with Dolphin 26.12. Other systems may need development packages to build the included sources locally. ARM64 requires a local build.

The tested Ubuntu and KDE neon packages have partial compatibility. Dolphin keeps its own file size format, hover and selection behavior in the file list.

[Requirements](docs/guide.md#requirements) · [Build from source](docs/guide.md#build-from-source) · [Troubleshooting](docs/guide.md#troubleshooting)

</details>

## One path, two window sizes

The current folder stays in view as you narrow the window. Click **…** to reach parent folders that no longer fit in the address bar. Press **Ctrl+L** to type a path.

<p align="center">
  <a href="docs/2.12.1/wide-en.png"><img src="docs/2.12.1/wide-en.png" width="61%" alt="Full path to Posters in a wide window"></a>
  <a href="docs/2.12.1/compact-en.png"><img src="docs/2.12.1/compact-en.png" width="34%" alt="Posters in a narrow window with the parent folder menu"></a>
</p>

## Icons and folders

Open **Design → Appearance → Compare icons**. Try the three styles side by side, then let Dolphin size the grid automatically or pick a size from 32 to 128 px.

| **Fluent** · default | **Minimal** | **Classic** |
| --- | --- | --- |
| Colorful folders and prominent file labels | Fine outlines for a lighter grid | Familiar shapes and softer colors |

<p align="center">
  <img src="docs/2.12.1/icons-en.png" width="62%" alt="Appearance compares the three icon styles and shows grid size and accent controls">
  <img src="docs/2.12.1/folder-en.png" width="35%" alt="Folder color and icon picker with a live preview of a purple star folder">
</p>

**Find a project at a glance.** Right-click a folder, choose **Customize folder** and pick a color and a symbol. Try a star for favorites or a box for archives. Use **Reset** to return to the original icon.

## Themes

New installations use **Onyx** by default. Updates keep your current theme.

Use any icon style with any theme. Select a screenshot to see it at full size.

| **Onyx** · Separate address and command bars | **Graphite** · Compact dark layout |
| :---: | :---: |
| [![Onyx in Documents](docs/2.12.1/onyx-en.png)](docs/2.12.1/onyx-en.png) | [![Graphite in Documents](docs/2.12.1/graphite-en.png)](docs/2.12.1/graphite-en.png) |
| **Slate** · Deep blue surfaces | **Porcelain** · Bright workspace |
| [![Slate in Documents](docs/2.12.1/slate-en.png)](docs/2.12.1/slate-en.png) | [![Porcelain in Documents](docs/2.12.1/porcelain-en.png)](docs/2.12.1/porcelain-en.png) |

## Transfers and drives

| **Keep copying while you browse** | **Keep your sidebar tidy** |
| --- | --- |
| Click **No transfers** at the bottom right, even when idle. Track copies, moves and extractions reported by Ark in Dolphin. | Open **This PC → Manage drives** to hide disconnected devices or bring back a drive you hid yourself. |
| [![Two paused copies in the transfer panel](docs/2.12.1/transfers-en.png)](docs/2.12.1/transfers-en.png) | [![Manage drives with hidden and recently disconnected devices](docs/2.12.1/drives-en.png)](docs/2.12.1/drives-en.png) |

## Updates and recovery

After a KDE update, open **Maintenance → Compatibility**. If the modules are incompatible, the launcher opens native Dolphin. [Understand the checks and local repair](docs/2.12.1/README.md)

<details>
<summary>See the compatibility check with Union</summary>

![Maintenance shows Dolphin and Qt versions and the Union style](docs/2.12.1/maintenance-en.png)

</details>

Open **Dolphin Design** from the Plasma application menu. Updates are manual by default. You can also choose daily or weekly notifications or automatic installation. To go back, open **Backups**, pick a snapshot and choose **Restore**. Snapshots cover your design and settings. Back up your documents separately.

[Update options](docs/guide.md#updates) · [Restore or uninstall](docs/guide.md#recovery) · [Local data](docs/guide.md#local-data)

---

Dolphin Design is an independent community project. Code, styles and project icons use [GPL-2.0-or-later](LICENSE). Color schemes adapted from KDE Breeze use [LGPL-2.0-or-later](LICENSE.Breeze). Each scheme includes its credits.

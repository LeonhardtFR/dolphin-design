[← Dolphin Design](../../README.md) · [Français](README.fr.md)

# Dolphin Design 2.13.5

## Collection and Organize

**Put together a concert folder.** The program is in Studio, the poster in Pictures and the audio track in Music. Select each file and press **Shift + Space**, or drag it onto **Collection** at the bottom of the window. Open the destination folder and choose **Collection → Copy here**. Clearing the collection leaves the originals in place.

**Tidy up Downloads.** Click **Organize**, select the file types you want to sort and choose **Preview moves**. Check the destinations before you confirm. Subfolders stay in place.

<p align="center">
  <a href="collection-en.png"><img src="collection-en.png" width="59%" alt="Three files from different folders ready to copy"></a>
  <a href="organize-en.png"><img src="organize-en.png" width="38%" alt="Choose which file types to move and where"></a>
</p>

Change the shortcut or hide Collection in **Design → Toolbar**.

## Find files faster

- Use the filter in the search field to narrow down the current folder. Save a search to reopen it from the sidebar.
- In Downloads, the icon grid can group files by date. Manual sorting takes priority.
- Collection fades in with text and icons in place, including at 125% and 150% display scaling.
- In **Organize**, use the pencil to edit a rule’s destination folder and extensions. Choose **Keep both** or **Skip conflicts** when names collide.

## A sidebar that follows your drag

The divider is easier to grab. It keeps tracking the pointer when you pause after the first few pixels or move quickly. The compact layout survives a restart.

**Drag the right edge of the sidebar** to the left. When the labels run out of room, the sidebar switches to icons. Drag back to restore the labels without releasing the mouse.

**Middle-click This PC**, a drive or a phone connected through KDE Connect. The destination opens in a background tab while your current folder stays active.

<p align="center">
  <a href="wide-en.png"><img src="wide-en.png" width="49%" alt="Full sidebar and five columns in Documents"></a>
  <a href="compact-en.png"><img src="compact-en.png" width="49%" alt="Compact sidebar, six columns and This PC in the background"></a>
</p>

Same window, same folder. On the right, the grid gains a column and **This PC** is ready in the second tab.

## A smaller offline launcher

The KDE launcher is a single offline download. It includes the signed kit, source code and eight theme previews. Older screenshots stay in the repository. The embedded data is split into short comment lines that KDE can skip while listing files.

This change applies to new downloads. Updating Dolphin Design leaves previously downloaded files untouched. If just one folder feels slow, check for an older installer. Once installation is complete, you can delete that file or store it in a ZIP archive.

## After a KDE update

Open **Dolphin Design → Maintenance → Compatibility** to check your Dolphin and Qt versions, widget style and features handled by native Dolphin. All four themes keep the view controls accessible when you narrow the window, including under Union.

![Maintenance shows Dolphin and Qt versions and the Union style](maintenance-en.png)

- **Library or style change**. The launcher checks changed components and tests loading in a temporary profile. Missing optional features leave the rest of the design available.
- **Incompatible release series**. Dolphin opens natively at the requested locations. With an intact source kit and the development tools installed, the manager attempts an offline rebuild. It waits for Dolphin to close before replacing files. It never closes windows or installs system packages. After failure it keeps the previous files and waits at least an hour before another automatic attempt for the same configuration.
- **Two early crashes**. After two detected fatal exits within the first 30 seconds, at most five minutes apart, the next launch uses native Dolphin. Open **Maintenance → Repair** to check and reactivate the design. File operations are never replayed automatically.

Repair uses the source of the installed version. Your update preference stays independent. If a local build is unavailable, use a kit compatible with your distribution. [Build requirements](../guide.md#build-from-source)

### When file rendering stays native

Some Dolphin packages draw files internally. On the tested Ubuntu and KDE neon packages, the manager reports **Partial** compatibility. Dolphin keeps its own file size format, hover and list selection behavior. The format control is disabled. Zoom controls, the selection toolbar and all four themes remain available.

To check another distribution, run `bash tools/test-compatibility.sh` in a disposable, unprivileged session with native Dolphin, build dependencies, Qt SVG plugins and KIO extras. It checks the four themes at 1,500, 580, 640 and 760 px. If the Union Qt Widgets plugin is present, a second test loads it explicitly. The full `build.sh` tests also check file rendering using `readelf` from binutils.

## Keep transfers in view

**No transfers** stays in the status bar at the bottom right. Click the indicator to open or close the panel, even when idle. Copies, moves and extractions never open it automatically. Pin the indicator to keep it visible between jobs.

In **Design → Toolbar**, set **Transfer panel transparency** from 0 to 12%. The default is 5%. Select 0% for an opaque background. Text and controls stay opaque.

The panel tracks extractions reported to Dolphin, including **Extract here** from the Ark plugin. When the plugin provides no percentage, an animation shows that the extraction is running. Jobs started in other applications stay outside Dolphin.

![Transfers panel with multiple copies](transfers-en.png)

## Customize Dolphin

New installations of version 2.13.5 use **Onyx** by default. Updates keep your current theme. To switch themes, open **Design → Appearance**.

In the manager, press **Alt+5** to open **Customize**. The controls reflect your existing preferences. If Dolphin is running, finish your transfers and close its windows. The manager repeats its checks automatically. Confirm to install or apply changes.

![Theme, icon and startup settings](customize-en.png)

- **Simple** groups the four themes, three icon styles, startup folder, transfer indicator and animations.
- **Advanced → Files** lets you move or hide the indicator, adjust panel transparency, show the live speed graph and collapse the panel when copies finish. Errors stay visible.
- **Display**, **Navigation**, **Toolbar** and **Motion** offer settings for density, accent color, toolbar actions and individual animations.

Your update preference is separate. If you selected manual updates, they stay manual.

## Menus and archives

KDE’s folder color palette no longer appears twice under **Show more options**. You can still use **View → Folder color** when folder customization is enabled.

For **Extract here** on a `.7z` archive, Dolphin Design limits the virtual memory of the 7-Zip process started by Ark’s plugin and requests a single decoding thread by default. Archives that require an unusually large dictionary may exceed the budget and fail. If an extraction stops, check for partial files and retry in an empty folder to avoid conflicts. Opening Ark separately does not apply this limit.

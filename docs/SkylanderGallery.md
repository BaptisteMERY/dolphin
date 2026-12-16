# Skylanders portal image gallery

This branch (`skylander-gallery`) shows the figures of the emulated Skylanders portal
(Tools → Emulated USB Devices → Skylanders Portal) as a grid of images. Dolphin doesn't come with
any figure images: you have to supply your own. Figures without an image get a colored tile with
their initials.

## Using the gallery

- Click a figure to select it.
- Double-click a figure to load it into the selected slot, or drag it onto any slot. The matching
  file of your collection is used if there is one. Otherwise, Dolphin offers to create it.
- Right-click a figure to load it, to create another copy of it, or to open the image folder.
- The slider below the grid changes the image size, which is remembered.

The background color of a tile shows the game (as before), and the band at the top shows the element.

## Adding images

Images go into `Skylanders/Images` inside the Dolphin user folder (File → Open User Folder):

- Linux: `~/.local/share/dolphin-emu/Skylanders/Images/`
- Windows: `%APPDATA%\Dolphin Emulator\Skylanders\Images\` by default

The folder is created when the portal window is opened for the first time. New images show up
without restarting Dolphin.

A file name is the name of the figure, followed by the extension. Case, spaces and punctuation don't
matter, so these are all the same:

| Figure | File name |
| --- | --- |
| Eruptor (LightCore) | `eruptor_lightcore.png`, `Eruptor (LightCore).png` |
| Spyro (Eon's Elite) | `spyro_eons_elite.png`, `Spyro (Eon's Elite).png` |

`<ID>_<variant>.png` works as well, with the same decimal numbers as in the Customize dialog (for
example `9_4614.png`). It is only used if there is no image with the name of the figure.

"Export Image File Names" writes `image_file_names.csv` to the image folder. It lists the expected
file name of every figure and whether an image was found for it.

**Use PNG.** It is the only common format that works everywhere. JPEG and WebP depend on Qt plugins:
Arch Linux has JPEG in `qt6-base` and WebP in `qt6-imageformats`, but the Qt version that Dolphin uses
on Windows has neither.

Square images with a transparent background look best. 512×512 is enough for the largest image size
on a high-DPI screen.

## Building

- Arch Linux: copy `Tools/arch-skylander-gallery/PKGBUILD` to an empty folder and run `makepkg -si`
  there. The package replaces `dolphin-emu`, and uses the same settings and saves.
- Windows: every push to the branch starts the "Skylander gallery builds" workflow. Download
  `Dolphin-skylander-gallery-windows-x64` from its page in the Actions tab.

Automatic updates are disabled in these builds, since they would install the official version.

## Rebasing on a newer version of Dolphin

```sh
git remote add upstream https://github.com/dolphin-emu/dolphin.git  # only needed once
git fetch upstream --tags
git switch skylander-gallery
git rebase upstream/master
git submodule update --init --recursive
git push --force-with-lease origin skylander-gallery
git push origin --tags  # the version number is derived from the tags
```

Most of the code is in new files (`SkylanderGallery.*` and `SkylanderThumbnails.*`), so conflicts can
only happen in `SkylanderPortalWindow.*` and in the file list of `DolphinQt/CMakeLists.txt`.

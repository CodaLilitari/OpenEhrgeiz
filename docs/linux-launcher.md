# OpenEhrgeiz for Linux

**[Download OpenEhrgeiz-US-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.1/OpenEhrgeiz-US-linux-x64.tar.gz)** · [Release v0.3.1](https://github.com/CodaLilitari/OpenEhrgeiz/releases/tag/v0.3.1) · [SHA-256](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.1/SHA256SUMS.txt) · [Launcher screens](screenshots/README.md#linux-launcher)

You need a 64-bit x86 PC, a system with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or later versions of them, a current Arch Linux, openSUSE Tumbleweed or SteamOS), and your own unmodified US disc (`SLUS-00809`). There is nothing to install: Python, the compiler and SDL3 are in the package, and setup works offline. Alpine and other systems without glibc will not do. Nobody has tried it on a Steam Deck yet.

The game, the launcher, the controls and the saves are the same as [on Windows](windows-launcher.md). This page has what differs.

## First run

1. Download the package and `SHA256SUMS.txt` from the same release, and compare them in your download folder:

   ```sh
   sha256sum --check --ignore-missing SHA256SUMS.txt
   ```

2. Extract the package where you can write, for example in your home folder. Then open **OpenEhrgeiz** in the new folder from your file manager, or here:

   ```sh
   tar -xzf OpenEhrgeiz-US-linux-x64.tar.gz
   ./OpenEhrgeiz/OpenEhrgeiz
   ```

   Keep the `app` folder beside it.
3. Drop your raw disc image or its CUE sheet on the window, paste its path or choose **Browse…**. Choose a player mode, then **Set up and play**. The launcher checks the disc, copies it and builds the player. **View log** shows the current stage. [What the disc image has to be](windows-launcher.md#disc-requirements).
4. From then on, open the same file and choose **Play**. The disc image is no longer needed. Keep a backup of it.

| First launch · Set up and play | Later launches · Play |
| --- | --- |
| [![OpenEhrgeiz one-time disc setup on Linux](screenshots/linux-setup.png)](screenshots/linux-setup.png) | [![OpenEhrgeiz ready to play on Linux](screenshots/linux-ready.png)](screenshots/linux-ready.png) |

Setup took two and a half minutes on a PC with two processor cores. The installed game takes about 728 MB, the extracted package 190 MB.

## Picture, sound and gamepads

- The launcher and the player run in X11 and Wayland sessions.
- The player draws with your graphics card, through Vulkan. Without a Vulkan driver it draws in software, at the PlayStation's own resolution.
- Sound goes to PipeWire, PulseAudio or ALSA, whichever your system has.
- [Keys, gamepads and player modes](../README.md#keyboard-and-gamepads) and [online play](windows-launcher.md#online-play) are as on Windows. The two systems can play each other, with the same release on both PCs.

## Saves and other files

Everything is in `~/.local/share/OpenEhrgeiz/us`, or in `$XDG_DATA_HOME/OpenEhrgeiz/us` if you have set that. The [files in it](windows-launcher.md#saves-and-recovery) have the same names and uses as on Windows. Close the game before you copy any.

- **Back up** `save.mcd` and `save2.mcd`, the two memory cards.
- **Moving between Windows and Linux:** set the game up on the new system, then copy the two cards over.
- **Removing the game:** delete the extracted folder and `~/.local/share/OpenEhrgeiz`. The second one holds your saves.

## Updates

**Check now** looks for a newer release. **Auto update checks** does so once a day and is off until you turn it on. If you accept an update, it is downloaded, checked and put in a folder of its own beside the current one, for example `OpenEhrgeiz-v0.3.2`. Your disc copy and saves stay in use. [Details](windows-launcher.md#optional-updates).

## If something goes wrong

- **Nothing opens.** Start it in a terminal to see the message: `./OpenEhrgeiz`.
- **A message about `GLIBC_2.35`.** Your system is older than the package supports.
- **“No file chooser is installed.”** **Browse…** needs the one of your desktop: a portal, or `zenity`. Drop the disc image on the window instead, or paste its path.
- **Setup or the game stops.** Look at **View log**, which is `setup.log` in the folder above. The [Windows guide](windows-launcher.md#saves-and-recovery) has the known cases.

## Command line

From the extracted folder:

```sh
./OpenEhrgeiz --setup-only --disc ~/Discs/Ehrgeiz.bin
./OpenEhrgeiz --smoke-test
./OpenEhrgeiz --verify-reference
./OpenEhrgeiz --play --mode mixed --kb-layout classic
```

The first three need no window, so they also work over SSH. `./OpenEhrgeiz --help` lists all options, online play included. [What they do, and the exit codes](windows-launcher.md#command-line-and-verification), is the same on both systems.

For the optional [local MCP tools](windows-launcher.md#local-mcp-control), this prints the entry for your client:

```sh
./app/python/bin/python3 -I -B -X utf8 ./app/psxmcp.py --print-config
```

## Building the package

GitHub builds the released package, on Ubuntu 22.04 ([workflow](../.github/workflows/packages.yml), [how releases are made](releasing.md)). To build one yourself on Ubuntu 22.04, install Python 3, GCC and the packages listed in [build_sdl3.sh](https://github.com/CodaLilitari/psyq-recomp/blob/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b/tools/linux/build_sdl3.sh), and run this in a checkout with its submodule:

```sh
python3 -B psyq-recomp/tools/get_build_tools.py linux ../downloads
bash psyq-recomp/tools/linux/build_sdl3.sh ../downloads/SDL3-3.4.22.tar.gz ../sdl3
python3 -B tools/package_linux.py --downloads ../downloads --sdl ../sdl3 --out ../OpenEhrgeiz-linux
```

What is in it and why, for both systems: [Packages for Windows and Linux](https://github.com/CodaLilitari/psyq-recomp/blob/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b/docs/packaging.md).

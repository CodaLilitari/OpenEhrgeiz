# OpenEhrgeiz for Linux

**[Download OpenEhrgeiz-US-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/OpenEhrgeiz-US-linux-x64.tar.gz)** · [Release v0.8.0](https://github.com/CodaLilitari/OpenEhrgeiz/releases/tag/v0.8.0) · [SHA-256](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/SHA256SUMS.txt) · [Launcher screens](screenshots/README.md#linux-launcher)

Use x86-64 Linux with glibc 2.35 or newer and your own media. The package includes Python, a compiler and SDL3. Setup and local play work offline. GitHub tests the package on Ubuntu, Debian, Fedora, Arch Linux and openSUSE. A physical Steam Deck remains untested.

## Native Versus

Select **PlayStation** or **Enhanced** and choose **Solo**, **Two players** or **Keyboard + pad**. Open **Native Versus** and select or drop your US image if prompted. You can play before setup. An installed disc works too.

Use up and down to select Player 1 or Player 2. Left and right change fighters. Enter or the south face button cycles outfits. Move down to **Arena** and use left and right to preview [all eleven stages](arenas.md). Choose **Start match**. Press **F1** for controls. For online play, Quest and the full move list, choose **Play (recompiled)** in the launcher.

**Try the new combat.** Pick Tifa and Han. Get close and tap **F** as P1 or the **east face button** to grab. As P2, try **U** or the **west face button** just as Tifa reaches. An early punch [interrupts the grab](screenshots/README.md#one-tick-changes-a-throw). If she catches Han, try Low to change Tifa’s throw. Choose first to two wins, then press **Enter** on the result screen for a rematch.

[Match guide](native-versus.md) · [Moves in v0.8.0](native-versus.md#more-inputs) · [Replayable combat screenshots](screenshots/README.md#native-combat) · [Arena gallery](screenshots/README.md#the-eleven-arenas)

## Native fighter

Select **PlayStation** or **Enhanced** and choose **Native fighter** on the main screen, even before first setup. The viewer opens a selected image or installed US disc automatically. You can also choose or drop a US BIN, single-track CUE or 2,048-byte data ISO on the viewer. This viewer only reads the data it needs. For normal play, keep the full raw image with XA audio and movies.

Press **V** for bind view, **C** to change outfits, **J** for joints, **Space** to pause and **F1** or gamepad **Start** for controls. You can also run `app/engine/ehrgeiz-fighter` directly. [Controls, frame export and how the native viewer works](native-fighter.md)

## First run

1. Download the package and `SHA256SUMS.txt` from the same release. Run the following in your download folder and look for `OpenEhrgeiz-US-linux-x64.tar.gz: OK`.

   ```sh
   sha256sum --check --ignore-missing SHA256SUMS.txt
   ```

2. Extract the package into a writable directory. Keep the `app` folder beside **OpenEhrgeiz**. Open the launcher in your file manager or use the terminal.

   ```sh
   tar -xzf OpenEhrgeiz-US-linux-x64.tar.gz
   ./OpenEhrgeiz/OpenEhrgeiz
   ```

3. Select an edition and player mode. Choose **Files and options** or **Choose files…**. Drop your files onto the launcher, paste their paths or use **Browse…**.
4. Choose **Set up and play** and leave the window open for the first build. [View log](screenshots/linux-working.png) shows progress.
5. Next time, select the installed edition and **Play (recompiled)** for console editions or **Play** for arcade editions. Switching editions reuses installed media. Keep the originals as a backup.

| First launch | Ready to play |
| --- | --- |
| [![Four edition choices](screenshots/linux-setup.png)](screenshots/linux-setup.png) | [![Press Play on a later launch](screenshots/linux-ready.png)](screenshots/linux-ready.png) |
| **Enhanced** | **Arcade · US** |
| [![Disc and optional World ZIP, enhancements and music](screenshots/linux-enhanced.png)](screenshots/linux-enhanced.png) | [![World parent and US program files](screenshots/linux-arcade-us.png)](screenshots/linux-arcade-us.png) |

- **[PlayStation](screenshots/linux-psx.png)** uses the [US SLUS-00809 CUE or raw BIN](windows-launcher.md#disc-requirements). Unpack a compressed disc backup first.
- **Enhanced** uses that same disc and shares the same memory cards. For arcade geometry and audio, add `ehrgeiz.zip`. With the disc alone, texture upgrades come from the PlayStation files. [Music, voices, textures and geometry](arcade-assets.md)
  - In **Files and options**, **Fighter detail** adds pose lighting and materials with **HD textures**. **Smooth fighters** steadies edges and rounds Koji’s elbows and knees. These [local GPU options](fighter-detail.md) start off, work with the disc alone and apply only to selected outfits. Choose **Apply options** to save them.
- **[Arcade · World](screenshots/linux-arcade.png)** needs `ehrgeiz.zip`. **Arcade · US** uses that plus `ehrgeizua.zip`. Keep the archives zipped. Neither arcade edition needs a disc. Press Right Shift, Tab on WASD, or Select / View to insert credit, then Enter or Start.

Setup of the PlayStation game needs about 750 MB of free space, and a rebuild as much again until it is done. Allow several GB for all editions and temporary files. On the tested Linux installation, the PlayStation directory used about 697 MiB, the full enhancement packs 373 MiB and each arcade player with board files about 55 MiB. A rebuild can temporarily keep both versions.

## Picture, sound and gamepads

- The launcher and player support X11 and Wayland. The game uses Vulkan where available and can fall back to software rendering at the original resolution. GPU texture replacements need the GPU renderer.
- Sound uses PipeWire, PulseAudio or ALSA. **F6** switches texture replacements on the GPU. **F7** switches between replacement and disc music in an enhanced fight.
- [Keys, gamepads and player modes](../README.md#keyboard-and-gamepads) work as on Windows. For [online play](online.md#with-the-launcher) use the same release and compatible editions.

## Saves and other files

The [local files](windows-launcher.md#saves-and-recovery) live under `~/.local/share/OpenEhrgeiz/us`, or `$XDG_DATA_HOME/OpenEhrgeiz/us` if set. Close the game, launcher and any MCP session before copying files.

- **Back up** `save.mcd` and `save2.mcd`, the two PlayStation memory cards.
- **Changing systems** requires setup on the destination. Back up the destination cards before copying over the originals. Windows and Linux use the same card format.
- **Removing the launcher** leaves the data directory in place. Keep that directory for an upgrade. Removing it also removes your saves and installed media.

## Updates

For a manual upgrade, extract v0.8.0 beside your old folder. Open it under the same Linux account and let it rebuild from the installed disc. The launcher reads the previous controls and update preference. It also keeps the **Fighter detail** and **Smooth fighters** settings from v0.5.0 through v0.7.0.

**Check now** checks GitHub. **Auto update checks** starts off. Enable it for daily checks. Before downloading an update the launcher asks for approval. It checks the package and opens the new copy in a separate folder beside the old one. [Details](windows-launcher.md#optional-updates)

## If something goes wrong

- **Nothing opens.** Run `./OpenEhrgeiz` in a terminal to see any error messages.
- **A message about `GLIBC_2.35`.** Check the glibc version on your system.
- **No file chooser.** **Browse…** needs a desktop portal or `zenity`. You can also drop the file on the window or paste its path.
- **Setup or play stops.** Look at **View log** or `setup.log` in the data directory. See [recovery steps](windows-launcher.md#saves-and-recovery).

## Command line

Run these examples individually inside the extracted `OpenEhrgeiz` directory. The Enhanced example reuses the installed disc.

```sh
./OpenEhrgeiz --setup-only --disc ~/Discs/Ehrgeiz.bin
./OpenEhrgeiz --edition enhanced --setup-only --arcade-zip ~/Arcade/ehrgeiz.zip
./OpenEhrgeiz --edition arcade --setup-only --arcade-zip ~/Arcade/ehrgeiz.zip
./OpenEhrgeiz --edition arcade-us --setup-only --arcade-zip ~/Arcade/ehrgeiz.zip --clone-zip ~/Arcade/ehrgeizua.zip
./OpenEhrgeiz --edition arcade-us --smoke-test
./OpenEhrgeiz --verify-reference
./OpenEhrgeiz --edition enhanced --play --music mixed --mode mixed --kb-layout classic --fighter-detail --smooth-fighters
```

Only the play example opens a game window. `./OpenEhrgeiz --help` lists the options. Both platforms use the same [options and exit codes](windows-launcher.md#command-line-and-verification).

For [local MCP control](windows-launcher.md#local-mcp-control), print the entry for a trusted client after setting up the edition you want.

```sh
./app/python/bin/python3 -I -B -X utf8 ./app/psxmcp.py --print-config
```

Run `./app/python/bin/python3 -I -B -X utf8 ./app/tools/native_mcp.py --print-config` for a separate [Native Versus test session](native-versus.md#offline-test-controls). Use `stages` to list the arenas and `start` with `{"stage":9}` to play on Elevator. Add `"until":"damage"` to `step` to stop on a hit. Call `combat` to inspect the move or `rematch` on the result screen.

## Building the package

GitHub builds the [Linux package](../.github/workflows/packages.yml) on Ubuntu 22.04. To do that locally, use a checkout with its submodule and install Python 3, GCC and the packages listed in [build_sdl3.sh](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/linux/build_sdl3.sh).

```sh
python3 -B psyq-recomp/tools/get_build_tools.py linux ../downloads
bash psyq-recomp/tools/linux/build_sdl3.sh ../downloads/SDL3-3.4.22.tar.gz ../sdl3
python3 -B tools/package_linux.py --downloads ../downloads --sdl ../sdl3 --out ../OpenEhrgeiz-linux
```

[Package contents](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/docs/packaging.md) · [How releases are made](releasing.md)

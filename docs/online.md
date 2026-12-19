# 2-Player Online Multiplayer (`OpenEhrgeiz`)

## Windows launcher v0.3.0

1. Both players complete [one-time setup](windows-launcher.md#first-run) with their own US discs. Use the same release on both PCs.
2. Choose **Online…**. For a direct match, choose **Direct host** on one PC and **Direct join** on the other. For a relay match, choose **Relay host** and **Relay join** with the same relay address and room code.
3. Choose **Use connection**, then **Play**. Each player uses P1 controls on their own PC. The guest presses Start at character selection to join.

[![OpenEhrgeiz connection options with Relay host selected](screenshots/windows-online.png)](windows-launcher.md#online-play)

The preview shows the connection form. See the [Windows network settings](windows-launcher.md#online-play) for ports and input delay. The separate source GUI adds lobby discovery.

OpenEhrgeiz supports deterministic 2-player online Versus over UDP using `psyq-recomp`'s clean-room netplay engine (`psyq-recomp/runtime/net.c`) and the zero-dependency Lobby Directory & NAT-Friendly UDP Relay server (`tools/lobby_server.py`). Both machines run the full device-free recompiled `EZ00.EXE` + 8 `ALLBIN.BIN` overlays (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`), exchange only 6-byte PlayStation controller readings per frame, and verify parity every 30 frames with 64-bit full-machine state fingerprints (`2 MB RAM + CPU registers + COP0 + 1 MB VRAM + GPU state`).

## Lobby browser in the source GUI (`tools/gui.py`)

Open the GUI (`Setup-and-Play.cmd` on Windows, `./setup-and-play.sh` or `python3 -B tools/gui.py` on Linux/macOS) and scroll to **Players, Controls & Online Lobbies**. Each peer uses the [primary keyboard layout or first gamepad](../README.md#keyboard-and-gamepads). The joining player uses Enter or gamepad Start even though the session assigns them to P2. The separate P2 keys only apply when both people play on one machine.

- **Host Online — Direct P2P (UDP Port):** Opens UDP port `7845` (configurable), automatically broadcasts your room on LAN (`UDP 7846`), and announces it to the configured Lobby Server (`UDP 7847`). Launches `EZ00.EXE` directly (or `BATFLG00` / `BATPNL00` if selected for 2P minigames).
- **Host Online — NAT-Friendly Relay Lobby:** Connects both players through `tools/lobby_server.py` (default `UDP 7847`) using a shared numeric **Room Code** (e.g. `1999`), requiring **zero router port forwarding** on either side.
- **Refresh Lobbies (LAN + Server):** Discovers open LAN rooms (`UDP 7846`) and remote Lobby Server rooms (`UDP 7847`) filtered to `SLUS-00809`. Click any room to auto-fill Join settings, then click **▶ Launch Game**.
- **Start Local Lobby/Relay Server (UDP 7847):** One-click toggle inside the GUI to run your own zero-dependency Lobby Directory + Relay Server right on your machine.

On *Ehrgeiz*'s Character Select screen, **Player 2 presses Start** (`Enter` or gamepad Start) to join live as Player 2 — unlocking instant 2P Versus matches across the entire roster including **Sephiroth**, **Cloud Strife**, **Tifa Lockhart**, **Godhand**, **Inoba**, and more!

## Running a standalone Lobby & NAT-Friendly Relay Server

```sh
python3 -B tools/lobby_server.py --bind 0.0.0.0 --port 7847
```

Both Lobby Directory (`PXLB`) and NAT-Friendly UDP Relay (`PXRL`/`PXNP`) run on the same UDP port with zero third-party dependencies.

## Command-line usage (Direct P2P and UDP Relay)

### Direct P2P (LAN or port-forwarded internet)

Player 1 (Host):

```sh
python3 -B tools/build_play.py --target ez00 \
    --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma \
    --host 7845 --input-delay 2 --run
```

Player 2 (Guest):

```sh
python3 -B tools/build_play.py --target ez00 \
    --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma \
    --join HOST_IP:7845 --run
```

### NAT-Friendly UDP Relay (no port forwarding required)

Player 1 (Host, Room `1999`):

```sh
python3 -B tools/build_play.py --target ez00 \
    --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma \
    --relay SERVER_IP:7847 --room 1999 --relay-host --input-delay 3 --run
```

Player 2 (Guest, Room `1999`):

```sh
python3 -B tools/build_play.py --target ez00 \
    --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma \
    --relay SERVER_IP:7847 --room 1999 --run
```

- Both players must use the same US `SLUS-00809` disc and target build. Use the same toolkit revision on both ends. The [handshake](https://github.com/CodaLilitari/psyq-recomp/blob/v0.1.0-preview.2/runtime/net.c) checks the entry point, function and overlay layout and widescreen projection. Verify your own disc separately.
- Memory cards (`--card` / `--card2`) are automatically disabled online so both peers start from identical deterministic state.
- Both peers must agree on expanded widescreen projection. F3 is locked online. Window scale and mute can differ.
- While playing, the window title displays live connection and ping status (`ONLINE P1 18ms`).

## Checking a match

[check_online.py](../tools/check_online.py) requires at least 30 frames. Each peer must reach its budget and produce the complete sequence of 30-frame fingerprints. The host must verify every checkpoint. Both final frames must be complete and identical. Relay runs also require forwarded packets and a clean worker shutdown.

## Earlier end-to-end verification (toolkit `6e0c9f5`)

Verified live between two independent `ehrgeiz-headless-ez00` processes over `127.0.0.1` UDP with `--disable-device sio0,cdrom,gpu,mdec,spu,dma` and simulated internet latency (`PSX_NET_LAG=25:5`, ~73–77 ms RTT, `--input-delay 4`), driving a full 1,560-frame 2-player Versus match (**Sephiroth** on Port 1 vs. **Cloud Strife** on Port 2, exchanging sword slashes and combos):

| Metric | Direct P2P UDP | NAT-Friendly UDP Relay (`tools/lobby_server.py`) |
| --- | --- | --- |
| Frames played | 1,560 | 1,560 |
| Simulated latency (`PSX_NET_LAG`) | `25:5` (77 / 74 ms RTT) | `25:5` (74 / 73 ms RTT) |
| Relay packets forwarded | N/A (direct) | 3,221 packets |
| 30-frame state fingerprints matched | **52 / 52 bit-identical** | **52 / 52 bit-identical** |
| Desyncs detected | **0** | **0** |
| Final 2P Versus frame parity | **Byte-for-byte identical** (`e7ad8f79e02fef89...`) | **Byte-for-byte identical** (`e7ad8f79e02fef89...`) |

![Sephiroth vs. Cloud Strife Online Versus](screenshots/ez00-online-sephiroth-vs-cloud.png)

After rebuilding the headless target, run the same scenario with the current checks.

```sh
python3 -B tools/check_online.py \
    --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

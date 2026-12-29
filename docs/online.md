# Online matches

## With the launcher

1. Use **v0.8.0 on both PCs**. Complete [Windows setup](windows-launcher.md#first-run) or [Linux setup](linux-launcher.md#first-run) with each player's own media. Windows and Linux can play together. Native Versus is local only.
2. Select compatible editions in the table below. Match the widescreen setting and open **Online…**.
3. For a direct match choose **Direct host** on one PC and **Direct join** on the other. The default UDP port is `7845`. For a relay, use **Relay host** and **Relay join**, the same relay address and a room number from 1 to 999999. The host selects an input delay from 1 to 30 frames. Start with 2.
4. Choose **Use connection** and **Play (recompiled)** for console editions or **Play** for arcade editions. Each person uses the [P1 controls](../README.md#keyboard-and-gamepads) on their own PC. The host plays P1 and the guest plays P2.

| First player | Compatible second player | Room ID in the source launcher | Start a match |
| --- | --- | --- | --- |
| PlayStation or Enhanced | PlayStation or Enhanced | `SLUS-00809` | The guest presses Enter or gamepad Start at character selection. |
| Arcade · World | Arcade · World | `EHR-EG2` | Both players insert a credit, then press Start. |
| Arcade · US | Arcade · US | `EHR-EG3` | Both players insert a credit, then press Start. |

Insert credit with **Right Shift**, **Tab** in the WASD layout or **Select / View** on the first gamepad. The guest uses the same keys as the host.

| [Windows](windows-launcher.md#online-play) | [Linux](linux-launcher.md#picture-sound-and-gamepads) |
| --- | --- |
| [![Windows connection options](screenshots/windows-online.png)](screenshots/windows-online.png) | [![Linux connection options](screenshots/linux-online.png)](screenshots/linux-online.png) |

The PlayStation session starts in the fighter with the settings supplied by the title program. Both players use original geometry online. Both launchers also omit **Fighter detail** and **Smooth fighters** for network play. Ordinary HD textures and audio preferences may differ. Online play leaves both memory cards disconnected. Changing PlayStation programs ends the session. Use **Offline** to return to local play.

## How the editions stay in step

Each PC runs its local game. The [network runtime](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/runtime/net.c) exchanges controller data over UDP and checks game state every 30 frames. Both peers need the same projection. F3 is locked during a match. Window size and mute are local choices. The title bar reports the connection and round-trip time.

**World and US have the same executable slice.** The [board adapter](../src/arcade/s12_glue.c) also identifies the complete program, banks and sound data before the handshake. Incompatible revisions are rejected before the first frame. Board state checks include bank selection, coin counts, latched inputs and audio sequencer state. For play with friends, use a trusted host or relay.

## Lobby browser in the source GUI

The packaged launchers take an address directly. For discovery, open [the source GUI](../tools/gui.py), select your edition and look for **Players, Controls & Online Lobbies**.

- A direct host listens on the chosen UDP port, advertises locally on UDP `7846` and can announce its room to the configured directory.
- **Refresh Lobbies** lists LAN and server rooms for the selected edition's ID. Selecting a room fills the join settings. If you change editions, refresh again.
- For a relay, both peers connect to the server on UDP `7847` by default. Use a different room number for each match.
- **Start Local Lobby/Relay Server** starts a directory and relay on your computer.

## Running a standalone Lobby & NAT-Friendly Relay Server

```sh
python3 -B tools/lobby_server.py --bind 0.0.0.0 --port 7847
```

Both Lobby Directory (`PXLB`) and NAT-Friendly UDP Relay (`PXRL`/`PXNP`) run on the same UDP port with zero third-party dependencies.

## Command-line usage (Direct P2P and UDP Relay)

Build the `top00` and `ez00` players first ([README](../README.md#play-in-an-sdl3-window-single-mode-or-chained-from-cold-boot)). [launch.py](../tools/launch.py) runs the title program unseen for five frames to get the game's settings, then starts the fighter. Both players start from the same settings, so options saved on a memory card do not apply online.

### Direct P2P (LAN or port-forwarded internet)

Player 1 (Host):

```sh
python3 -B tools/launch.py --play --start ez00 --no-chain \
    --exes ../psx-work/ehrgeiz/extracted \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers \
    --host 7845 --input-delay 2
```

Player 2 (Guest):

```sh
python3 -B tools/launch.py --play --start ez00 --no-chain \
    --exes ../psx-work/ehrgeiz/extracted \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers \
    --join HOST_IP:7845
```

### NAT-Friendly UDP Relay (no port forwarding required)

Player 1 (Host, Room `1999`):

```sh
python3 -B tools/launch.py --play --start ez00 --no-chain \
    --exes ../psx-work/ehrgeiz/extracted \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers \
    --relay SERVER_IP:7847 --room 1999 --relay-host --input-delay 3
```

Player 2 (Guest, Room `1999`):

```sh
python3 -B tools/launch.py --play --start ez00 --no-chain \
    --exes ../psx-work/ehrgeiz/extracted \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers \
    --relay SERVER_IP:7847 --room 1999
```

## Checking a match

[check_online.py](../tools/check_online.py) requires at least 30 frames. Each peer must reach its budget and produce the complete sequence of 30-frame fingerprints. The host must verify every checkpoint. Both final frames must be complete and identical. Relay runs also require forwarded packets and a clean worker shutdown.

## Release checks for v0.8.0

The [package checks](releases/v0.8.0-checks.json) used **Play (recompiled)** for PlayStation and **Play** for the two arcade editions. [Native Versus](native-versus.md) is local.

A Windows x64 host and a Linux x64 guest under WSL exchanged local UDP datagrams through a forwarding process with a four-frame input delay. A separate relay test used two players on the same operating system. Each pair produced identical state logs and final frames. The final frame hashes also match [v0.7.0](releases/v0.7.0-checks.json) and [v0.6.0](releases/v0.6.0-checks.json).

| Match | Frames | Matching checks in each run | Relay test | Final frame SHA-256 prefix |
| --- | ---: | ---: | --- | --- |
| PlayStation, local sound choices differ | 1,560 | 52 of 52 | Linux | `ab358a602124` |
| World EG2 | 2,750 | 91 of 91 | Windows | `d7875b5f9f13` |
| US EG3 | 2,750 | 91 of 91 | Linux | `f0bf8a0403ce` |

A separate World versus US check on each system rejected the guest before the first frame. The tests verify synchronization on a local connection. Both peers sometimes waited for inputs. These runs do not measure Internet latency or test NAT traversal.

[![Two-player System 12 US match at frame 2750](screenshots/arcade-us.png)](screenshots/arcade-us.png)

## Release checks for v0.6.0

The [v0.6.0 results](releases/v0.6.0-checks.json) include the same three matches, relay checks and cross-revision refusals. Their final frame hashes match [v0.5.0](releases/v0.5.0-checks.json).

## End-to-end verification (21 December 2026)

Two independent `ehrgeiz-headless-ez00` processes over `127.0.0.1` UDP, with `--disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers`, simulated latency (`PSX_NET_LAG=25:5`) and `--input-delay 4`, play 1,560 frames of 2-player Versus, **Sephiroth** on port 1 against **Cloud Strife** on port 2:

| Metric | Direct P2P UDP | NAT-Friendly UDP Relay (`tools/lobby_server.py`) |
| --- | --- | --- |
| Frames played | 1,560 | 1,560 |
| Round trip measured by host / guest | 97 / 95 ms | 102 / 104 ms |
| Relay packets forwarded | none (direct) | 3,288 |
| 30-frame state fingerprints matched | **52 / 52** | **52 / 52** |
| Desyncs | **0** | **0** |
| Final frame, both peers | `ab358a602124a507...` | `ab358a602124a507...` |

The windowed players reach the same final frame through `tools/launch.py`. The v0.3.0 verification of 19 December ended on `e7ad8f79e02fef89...`, the same match without the title program's settings.

![Sephiroth vs. Cloud Strife Online Versus](screenshots/ez00-online-sephiroth-vs-cloud.png)

To repeat it, build the `top00` and `ez00` headless targets and keep `TOP00.EXE` next to `EZ00.EXE`:

```sh
python3 -B tools/check_online.py \
    --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE \
    --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

## Windows against Linux

The [two packages of v0.3.1](handoff.md#release-v031-for-windows-and-linux) were set up from the disc, the Windows one under Wine, and played the match above against each other, with the same simulated latency: Windows as host and Linux as host, each direct and through the relay. All four matches agreed in 52 of 52 state fingerprints and ended on the same frame, `ab358a602124a507...`.

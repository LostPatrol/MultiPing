<!-- Describe the two installation options and the local Unreal build. -->
# Multi-Ping

Keep the last three laser pointer pings from each dwarf in Deep Rock Galactic. Each marker shows the sender, that player's ping number and the elapsed seconds. Use the normal laser pointer and Fire. Private waypoints keep their usual controls.

## Installation

Import **one** Multi-Ping ZIP into MINT and integrate your loadout before starting the game.

| Package | Who installs | What players see |
| --- | --- | --- |
| Client | Anyone who wants the local history | Your view keeps earlier pings from each player. Other players keep their normal view. |
| Host | The player hosting the mission | The host retains the original networked markers. Guests can see the extra stock markers with no installation. Install Client on a guest for the additional labels. |

Both variants are Blueprint Paks. Neither requires UE4SS, a custom DLL or Mod Hub. They share the same package name, so switch packages instead of loading both at once.

## Behavior

- The fourth point retires the oldest point from that sender. A repeat within 35 cm or on the same pawn refreshes the marker.
- A new ping gets a new number, even when refreshing a point. Each viewer counts the pings they receive per character during the mission. Joining late, changing characters or clicking faster than the network can deliver may produce different numbers or elapsed times.
- The default lifetime is 20 seconds. Only players with the mod see the number and elapsed time.
- The Client version reuses the game's sphere mesh and class material for earlier hits. It preserves the normal duration of sounds, outlines and target commands.
- The Host variant leaves the original pointer slot alone in solo play.
- [Tactical Ping Wheel](https://github.com/LostPatrol/TacticalPingWheel) v0.2.0 or later can show a separate warning, question or regroup badge above each annotated ball. The wheel is optional.

## 中文使用说明

用 MINT 导入一个版本。想在自己屏幕上保留队友的多个光球，选 **Client**。自己开房并希望未装 Mod 的队友也能看到多个原版光球，选 **Host**。两版都能在本机显示玩家名、序号和已过秒数，同一台机器只装其一。

照常用激光笔标记。每人保留最近 3 处，持续 20 秒。重复标记同一个角色或距离已有落点 35 厘米以内的位置会刷新该点。序号按本机本局收到的标记累加，刷新也会计数。中途加入时，序号和时间可能与队友不同。

搭配 Tactical Ping Wheel v0.2.0 或更新版本时，每个带类型的标记会独立保留警告、疑问或集合图标。只用 Multi-Ping 也能正常保留光球、编号和时间。

## Build

Use PowerShell 7.4 or newer, Unreal Engine 4.27.2 and a Visual Studio C++ toolchain. Run from the repository root.

```powershell
./scripts/Build-Pak.ps1
./scripts/Build-Pak.ps1 -HostSharing
```

Use `-Capacity` and `-Lifetime` to choose a per-player limit and lifetime in seconds at build time. Set `-EngineRoot` or `-BuildRoot` to change the engine and scratch paths. Import the generated ZIP from `dist/`.

The code is MIT licensed. The Pak uses the installed game’s marker assets at runtime. Deep Rock Galactic and its assets belong to their respective owners.

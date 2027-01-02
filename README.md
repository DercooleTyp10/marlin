# Marlin

[![Build](https://github.com/DercooleTyp10/marlin/actions/workflows/build.yml/badge.svg)](https://github.com/DercooleTyp10/marlin/actions/workflows/build.yml)

A small, quiet mod menu for GTA VI's story mode. It is a plugin for [ViceHook](https://github.com/0x000NULL/vicehook) and needs only one file from it, `ViceHook.dll`.

![Marlin's search, mod shop, weapon attachments and speedometer](docs/preview.png)

*Rendered outside the game from the menu's own drawing calls.*

## Features

- **Player:** god mode, stamina, noclip, wanted level, any amount of money, and how the game rates Jason and Lucia
- **Characters:** become or spawn anyone, with bodyguards, animations and clothes
- **Vehicles:** spawning, a full mod shop, a garage for saved builds, and auto drive
- **Your own vehicles:** a list of every car the ScooterBros app has for you; pick one and it is delivered
- **Manual gearbox:** with neutral, shift with Page Up / Down or a pad
- **Gauges:** a dashboard for each car, with real revs, gear and fuel (below)
- **Speedometer:** a small one on the minimap with a speed limit sign, instead of the gauges or with them
- **Weapons:** loadouts, attachments and finishes
- **World:** weather, time, traffic, teleports, object placing and a sandbox
- **Search that stays on topic:** Tab searches only the list you are in; elsewhere it finds options

## Gauges

Every vehicle has a dashboard that suits it, in its own colours and with scales that end where the car does.

![Fifteen of the dashboards](docs/gauges.png)

Choose between gauges, the small speedometer or both under **Vehicle > Speedometer > Show**.

## Requirements

- GTA VI **1.0.2.1** (build 1794606036). Features that depend on game addresses turn themselves off on any other build.
- `ViceHook.dll` from [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) **0.28.1** or newer. Nothing else from ViceHook is needed: no installer, no ViceMenu, no loader

Marlin is for **story mode only**.

## Install

1. Download the [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) zip for Windows and copy only `bin\ViceHook.dll` into the `mods` folder beside `vodka.exe`. Skip its `install.bat`: that also sets up a second menu. If you already have a `ViceHook.dll` there, keep it if it is 0.28.1 or newer.
2. Download `Marlin-…-Windows-x64.zip` from the [latest release](https://github.com/DercooleTyp10/marlin/releases/latest). It is ready to use; nothing has to be compiled.
3. Unzip it into the same `mods` folder, so that `Marlin.asi` is right beside `ViceHook.dll`. In the VODKA launcher, switch on ViceHook and Marlin under **Mods**.
4. Start the story and press **F4**.

**Back up your save first.** Money, reputation, attachments and changes to your own vehicles can end up in it.

### Check a download

Each release has a `SHA256SUMS.txt`. In PowerShell, this should print the value listed there for the file:

```powershell
(Get-FileHash .\Marlin-v1.9-Windows-x64.zip).Hash.ToLower()
```

## Keys

| Key | What it does |
| --- | --- |
| F4, or RB + D-pad Left | Open or close |
| Arrows, numpad | Move and change values |
| Enter / Backspace / Esc | Select / back / close |
| Tab | Search |
| Y | Keep a row under Favourites |
| H, then a key | Give a row a hotkey |
| R / Delete | Rename / remove something you saved |
| Page Up / Down | Change gear, with the gearbox on Manual |

Settings are kept in `mods\Marlin.ini`. Delete it to start fresh.

## Good to know

- Speed limits are estimated from the kind of road.
- Deliveries are free. ScooterBros takes $1 and Marlin pays it back; daily credits are not used. **My vehicles > How it comes > At once** puts the car beside you instead.
- Go back to your own character before missions, and don't save from the pause menu as someone else.

## Build

You need Python 3 and Git. The compiler comes from pip, so this works on Linux, macOS and Windows (Git Bash).

```sh
git clone https://github.com/DercooleTyp10/marlin
cd marlin
git clone --depth 1 --branch v0.28.1 https://github.com/0x000NULL/vicehook
pip install ziglang==0.17.1
./build.sh
```

This writes `Marlin.asi`. Set `VH` if ViceHook's source is somewhere else. The `Corresponding-Source` zip of a release already has ViceHook's part in it, so there you only need the last two commands.

## Source

| Path | Contents |
| --- | --- |
| `src/marlin.cpp` | Core: input, drawing, settings, most actions |
| `src/features.h` | Characters, objects, sandbox |
| `src/drive.h` | Gearbox, speed limits, own vehicles, delivery |
| `src/stall.h` | Hides the drawings while the game is paused |
| `src/gauges.h` | The gauges in the game: engine data, placement |
| `src/dash.h`, `dash_cars.h` | The gauges' painter, the designs and which car has which |
| `src/shop.h` | Mod shop and weapon attachments |
| `src/pages.h` | The menu's pages |
| `src/standing.h` | Criminal profiles, the relationship, trackers |
| `src/addons.h` | Pages of other ViceHook plugins |
| `src/data.h`, `parts.h`, `attachments.inc`, `fonts.inc` | Generated name and part tables, typefaces |
| `tools/` | Scripts that generate `data.h`, `parts.h`, `fonts.inc` and the release notes |
| `package/` | The readme shipped with a release |

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Changes are listed in [CHANGELOG.md](CHANGELOG.md).

## Credits and license

Marlin is [MIT licensed](LICENSE). It stands on ViceHook by Ethan Aldrich, GTA VI Landmarks Data by gtadb.org, and open typefaces in the gauges. Details are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. No game files are included.

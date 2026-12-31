# Late Join

Join a hub quest **after** its host has already departed, in *Monster Hunter Generations Ultimate* **1.4.0** on Switch
emulators. A [Forge](https://github.com/Fexty12573/forge) plugin.

The original game closes a quest the moment it departs. With this, it stays on the Quest Board until the hunt is over:
sign up, go to the gate and ready up as usual, and you are let into the running quest.

## What you need
- MHGU / MHXX with update **1.4.0** (on any other version the plugin turns itself off)
- [Forge](https://github.com/Fexty12573/forge) **2.0.0 or newer**
- **Every hunter in the quest needs the plugin.** If one of them doesn't have it, the quest closes when it departs, as in
  the original game, so nobody ends up in a quest with a hunter the others can't see.

This is for emulators only: on the [MHGURecomp](https://github.com/morerokk/MHGURecomp) PC port the plugin turns itself off.
There, late join is part of the port itself (same logic, since
[pull request 622](https://github.com/morerokk/MHGURecomp/pull/622)). With version 0.25.3 of the port or newer, emulator and PC
players in the same crossplay hub can late join each other's quests.

## Install
1. Download `LateJoin-<version>.zip` from the Releases page.
2. Put the `LateJoin` folder from it into the game's mods folder (Ryujinx: right-click the game > Open Mods Directory).
3. Start the game. Forge's log says `[LateJoin] ready, 15 hooks`.

## In the game
The Quest Board shows one of these on a quest that has departed:

| Ribbon | Meaning |
|---|---|
| **Late Join: Open** | it can be joined |
| **Late Join: Closed** | it can't: it is still loading or already over, or a hunter in it doesn't have the plugin |

- The newcomer gets the same monsters with the same HP, and their hits count for everybody.
- The newcomer gets the quest as it stands: faints and reward, what is left to hunt or deliver, the supply box, the later
  monsters of a hunt-a-thon, broken walls and rocks, in a siege (Lao-Shan Lung) the fort and the Dragonator, and how far the
  fight with Ahtal-Ka is. If the quest ends while they are still loading, it ends for them too.
- Palicos follow the game's own rule: with two hunters they stay, with a third they leave.
- Prowlers work, as host, as early joiner and as latecomer.

## Known limits
- After joining, a monster can stand in the wrong place for a moment, until its next action.
- Version 1.0.0 doesn't tell a newcomer how far the quest is, nor listens to it. It can still play with newer ones, but for
  that everybody in the quest should have the newer one.
- Tested on one PC: up to four players with one of them in Ryujinx, and a crossplay hub of two PC port players and Ryujinx.
  **Not tested:** several real emulators together, and play over the internet. Reports are welcome.

## How it works
`src/latejoin.inc` has the logic. It is made from `runtime/hle/latejoin.c` of the PC port, where the header explains the
design, by `make from-recomp RECOMP=<MHGURecomp source>`: change it there, not here. `src/recomp_shim.h` and
`src/latejoinmod.cpp` stand in for what the port gives that file, with Forge hooks and the game's own sockets.

The plugins tell each other once a second that they can do this (16 bytes), as UDP broadcasts on port **47319** inside the local
play network. The quest's progress only goes out when somebody needs it: while a newcomer waits at the gate or loads, when it
changes with a late joiner in the quest, and when a late joiner's game asks. The PC port sends and hears the same messages in
crossplay. The Lag Compensation plugin uses 47318: the two run side by side and neither needs the other.

## Build
Needs [devkitARM](https://devkitpro.org/wiki/Getting_Started) and Python 3.

```
make DEVKITPRO=C:/devkitPro            # build/latejoinmod.nro
make DEVKITPRO=C:/devkitPro package    # release/LateJoin-<version>.zip
```
On Windows `.\build.ps1` does the same from PowerShell.

## License
Copyright (c) 2026 Huss3A. [CC BY-NC 4.0](LICENSE): use, change and share it, give credit to Huss3A, don't sell it.
`plugin.ld` and `src/crt0.s` come from Fexty's Forge and keep its MIT licence ([LICENSE-Forge-MIT.txt](LICENSE-Forge-MIT.txt)).
No game files are included. Not affiliated with Capcom.

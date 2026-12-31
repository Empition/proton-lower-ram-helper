# Tests

## Version 0.1.0

**Seen on a real PC** (Nobara 44, KDE Plasma 6.8.4, 32 GB RAM, original GE-Proton 11-19, 31 December 2026). RAM and swap of the whole program, a few seconds to one minute after a fresh start, one measurement each:

| Program | Without | With | |
|---|---|---|---|
| Epic Games Launcher 0.139 | 4,497 MB | 1,463 MB | library, friends and store open, games start |
| Vortex 2.13 | 3,165 MB | 1,573 MB | 35 mods listed, mod files and drives unchanged |
| GOG Galaxy 2.1 | 2,120 MB | 1,031 MB | store opens, game starts |
| Ubisoft Connect | 2,268 MB | 2,164 MB | works, almost no gain |
| Battle.net | 1,589 MB | 1,501 MB | up to the sign-in window, almost no gain |
| Logitech G HUB, in the tray | 297 MB | 241 MB | both devices found |

- Kingdom Come: Deliverance II, started from Epic: 24 minutes of play with an earlier test build, at least 9.4 GB RAM free, no memory errors
- Cyberpunk 2077 with mods, Hogwarts Legacy, Red Dead Redemption 2: opened as far as the menu or start screen
- 126 million bytes compared between memory and file, in 64 and 32 bit: 0 wrong

The version in this repository differs from the measured test build only in a removed switch for anti-cheat games and in the command `proton-lower-ram-helper`.

**Automatic** (`tests/run.sh`, on GitHub with Ubuntu 24.04 and its Wine): the command with Lutris settings in an empty home folder, install and remove, and 13 checks with a real Windows program under Wine: every byte is right, damaged copy, no write access, four starts at once, changed file, off switch, anti-cheat folder, private memory per process.

**Not tested:** Steam, Heroic, other distributions on a real PC, AMD graphics, long sessions, online games, GTA V.

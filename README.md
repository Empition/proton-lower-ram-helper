# Proton Lower RAM Helper

**Epic, Vortex, GOG and other Windows programs need up to three times less memory on Linux.**

> Unofficial fan project. Not made, approved or supported by Valve, Epic Games, GOG, Nexus Mods, Logitech, Ubisoft or Blizzard.

![Memory with and without the helper: Epic 4,497 and 1,463 MB, Vortex 3,165 and 1,573 MB, GOG 2,120 and 1,031 MB](docs/memory.png)

## What you get

- **More free memory for your game.** The launcher beside it no longer takes 3 to 4 GB.
- **No new Proton.** It works beside the Proton or Wine that you already have, and changes nothing in it.
- **Easy to undo.** One command switches it off. Your old Lutris settings are kept.

It does **not** give you more FPS, and it does not save graphics memory.

## Is it for me?

Yes, if you use Windows launchers or tools on Linux and your memory is often full. You need about **5 minutes**. You copy a few commands, you do not need to understand them.

It helps programs that are built like a web browser and whose files Wine cannot share: Epic, Vortex and GOG gained a lot. Ubisoft Connect and Battle.net gained almost nothing, so leave it off there.

## Install

You need a PC with an Intel or AMD processor and Git. No administrator password.

```bash
git clone https://github.com/Empition/proton-lower-ram-helper
./proton-lower-ram-helper/install.sh
```

- **Update:** `cd proton-lower-ram-helper`, then `git pull`, then `./install.sh`
- **Remove:** `./install.sh --remove` (switches it off everywhere in Lutris first)

## First steps with Lutris

1. See what you have:
   ```bash
   proton-lower-ram-helper list
   ```
2. Switch it on, with the name from the list:
   ```bash
   proton-lower-ram-helper on "Epic Games Store"
   ```
3. **Close the program completely** (also its icon next to the clock) and start it again.
4. Look at the result while it runs:
   ```bash
   proton-lower-ram-helper memory
   ```

Off again: `proton-lower-ram-helper off "Epic Games Store"`, or `off all`.

**Good to know:** a game that you start from Epic or GOG gets the setting of that launcher.

## Steam and Heroic (not tested yet)

**Steam:** right-click the game > Properties > Launch options:

```
proton-lower-ram-helper run %command%
```

**Heroic:** game settings > Advanced > Wrapper command: `proton-lower-ram-helper`, arguments: `run`

**Other starters:** put `proton-lower-ram-helper run` in front of the command.

## Online games

The helper stays out by itself when it finds the files of BattlEye, EasyAntiCheat, AntiCheatExpert or EA's anti-cheat beside a game, and in Red Dead Redemption 2 and GTA V. It cannot recognise every protection. **If you play online, do not switch it on for that game.**

## If something goes wrong

- **A program does not start or behaves strangely:** switch it off (`off "Name"`), close the program completely, start it again. Then please [tell us](../../issues).
- **It uses disk space:** each Windows environment gets a folder `.winemem` with copies of the big program parts, on the test PC 0.2 to 1.1 GB. `proton-lower-ram-helper clean` deletes them; they are made again when needed.

> **Beta.** So far used on one real PC only (Nobara 44, KDE, GE-Proton 11-19), for one evening. Long sessions are not proven yet. Please [tell us](../../issues) what works for you.

---

# For IT professionals

| Document | Content |
|---|---|
| [How it works](docs/HOW-IT-WORKS.md) | cause, solution, files it writes, limits |
| [Tests](docs/TESTS.md) | what was measured, what was not |
| [Security](SECURITY.md) | how to report a problem privately |
| [Contributing](CONTRIBUTING.md) | what helps most |
| [Changelog](CHANGELOG.md) | versions |

The two small libraries in `lib/` are built from `src/winemem.c`. Prefer your own build? `./install.sh --build`

It was written with the AI assistant Claude and has **not** had an independent security review.

## Thanks

The cause was first found and repaired by others, as changes to Wine itself: [synapse-linux #1](https://github.com/adds39939/synapse-linux/pull/1) and [aurora-steam-native #82](https://github.com/aurora-silicon/aurora-steam-native/pull/82). This project is its own code and needs no changed Wine.

## Licence

[Free for the community. Not for sale.](LICENSE) You may use, read, change and share it for free. **Nobody may sell it.** Because of this it is officially "source available" and not "open source".

Made by [Empition](https://github.com/Empition) with Claude.

# JhoMod Loader

Runs menu mods in Cyberpunk 2077 on PC (game patch 2.51). Install it once, add your mods, press **F6** in the game.
It contains no mods: each one is a separate download.

## What it does

- F6 works from the first run. There is no key setup window.
- Players only see the menus. The modding tools are hidden; to show them, set
  `"show_tools": true` in `plugins/jhomod_loader/config.json`.
- If the game version is not supported, or the loader cannot start, it says so and the game opens normally.
- It has its own mods folder: `bin/x64/plugins/jhomod_loader/mods`.
- If another loader of the same kind is already installed, this one stays off, so they do not clash, and it says so.
- Safe mode: if the game closes twice in a row while starting, the loader stays off the next time, so the game can open.
- A damaged settings file does not stop the loader, and settings are saved without leaving half-written files.
- Mods can only open files in their own folder.

## Safety

- None of its code connects to the internet, and it does not collect data.
- Each download is built from this public code by GitHub Actions, never on a private computer.
- Files taken from other projects are fixed to one version and checked with SHA-256.
- Every build loads the real plugin on Windows in several situations and is scanned with Microsoft Defender.
  The results are public in the **Actions** tab. These checks do not replace a test in the game.
- To check where a file comes from:
  `gh attestation verify jhomod_loader.asi --repo hexdrifter-creator/JhoMod-Loader`

## Build

Every push builds the mod with GitHub Actions (tab **Actions**, last run, **Artifacts**).
To build it yourself on Windows, see [BUILD.md](BUILD.md).

## License

GPL-3.0 with [additional permissions](LICENSE-EXCEPTION). Unofficial modified version of a free program: see [NOTICE](NOTICE.md).
The JhoMod name, logo and character, and the Max Menu mod, are not part of this program or its license.

# JhoMod Loader

Opens JhoMod menus in Cyberpunk 2077 on PC. It is a **modified, unofficial version of
[Cyber Engine Tweaks](https://github.com/maximegmd/CyberEngineTweaks)** 1.39.2 (game patch 2.51).
It is not made, endorsed or supported by the Cyber Engine Tweaks team or CD PROJEKT RED.
Please do not report its problems to them.

## What changes from Cyber Engine Tweaks (December 2026)

- F6 opens the menu from the first run. There is no key setup window.
- The console, the TweakDB editor and the other modding tools are hidden.
  To show them, set `"show_tools": true` in `plugins/jhomod_loader/config.json`.
- It has its own folder, `plugins/jhomod_loader`. Mods are still read from
  `plugins/cyber_engine_tweaks/mods`, so the same mod works with either loader.
- If the original Cyber Engine Tweaks is installed, this loader stays off and lets it work.
- If the game version is not supported, or the loader cannot start, it says so instead of failing silently.
- A damaged settings file no longer stops the loader, and settings are saved without leaving half-written files.
- Mods can only open files in their own folder, also through `io.input` and `io.output`.

`git log` shows the date of every change.

## Safety

- No code of its own connects to the internet, and it does not collect data.
- Each download was built from this public code by GitHub Actions, never on a private computer.
- The files taken from other projects are fixed to one version and checked with SHA-256.
- Every build loads the real plugin on Windows (other program, unknown game version, original loader present)
  and is scanned with Microsoft Defender. The results are public in the **Actions** tab.
  These checks do not replace a test in the game.
- To check where a file comes from:
  `gh attestation verify jhomod_loader.asi --repo hexdrifter-creator/JhoMod-Loader`

## Build

Every push builds the mod with GitHub Actions (tab **Actions**, last run, **Artifacts**).
To build it yourself on Windows, see [BUILD.md](BUILD.md).

## License

GPL-3.0 with the additional permissions in [LICENSE-EXCEPTION](LICENSE-EXCEPTION), like the original.
All credit for the original program goes to the Cyber Engine Tweaks authors; their notices are kept.
The full original history is in [their repository](https://github.com/maximegmd/CyberEngineTweaks/tree/v1.39.2), tag v1.39.2.
The JhoMod name, logo and character, and the Max Menu mod, are not part of this program.

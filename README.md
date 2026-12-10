<!-- Player-facing scope and installation for the host-side test mod. -->
# Normal Wave Skip Fix

Recovers Deep Rock Galactic's unannounced natural waves when the stock director cannot find a spawn center. It prefers points reachable by at least one dwarf. A verified exit outside a Gunner shield can recover the wave immediately. Persistent isolation gets a final search around the game's team midpoint after a short retry window.

**Test prerelease for Windows Steam build `27284476`.** Install on the host or solo instance. Joining players can use the unmodified game.

## Install

1. Download the ZIP from the [v0.2.0 prerelease](https://github.com/LostPatrol/NormalWaveSkipFix/releases/tag/v0.2.0). Close the game and enable UE4SS in MintCat.
2. Choose **Add Mod → Local**, select the ZIP, enable the mod, and save.
3. Launch through MintCat. The log beside the DLL reports `hooks_active` when the game build matches.

For a manual UE4SS Lite install, extract `main.dll` into `FSD/Binaries/Win64/ue4ss/mods/NormalWaveSkipFix/main.dll`. Close the game and remove that DLL to uninstall.

## What to test

- Split the party between two areas. Check whether a wave recovers when its first reference dwarf fails the connectivity check.
- Place an active Gunner shield across a short tunnel mouth. Compare the same squad position with and without the shield. Check where the wave appears and whether the enemies can reach that side of the shield.
- Temporarily seal the squad off, then reopen a route within the recovery window. Check that one wave enters the stock queue.
- Stay isolated until the retry window ends. A final recovery can spawn enemies on the far side of the blockage. They can reach the squad once a route opens.

The host's chat shows one line per recovery outcome, for example `NormalWaveSkipFix: shield-success` or `NormalWaveSkipFix: direct-center-success`. Success is shown when the first enemy from the recovered wave is created. `NormalWaveSkipFix.log` records each attempt, queue submissions and creation outcomes.

See [build from source](docs/build.md) for the Windows build requirements.

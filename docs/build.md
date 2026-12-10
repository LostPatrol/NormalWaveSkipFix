<!-- Build requirements and runtime boundaries for maintainers. -->
# Build from source

Install PowerShell 7, Visual Studio C++ with x64 MASM and a Windows SDK. Check out [Enemy Wave Indicator at 518b108](https://github.com/LostPatrol/EnemyWaveIndicator/tree/518b10875f77d29ed198d85e5ba160fe70e3758b) next to this repository for MinHook and the shared PE validation header.

```powershell
pwsh -File .\scripts\Build.ps1 -GameExe '<path to FSD-Win64-Shipping.exe>'
```

Use the locally installed Windows Steam build `27284476`. The script validates the real executable, checks detour construction on a scratch image, runs offline recovery checks and writes the ZIP to `dist/`. Specify `-BuildDirectory` to retain build evidence at a chosen location.

## Runtime

- `Bindings.h` holds the reviewed PE identity, return sites and field offsets. `main.cpp` intercepts the two natural-wave difficulty and interval samples and preserves the stock dispatch chain. Compare the native call sites, ABI and data offsets before supporting another build.
- `Navigation.cpp` keeps stock successes and tries recovered centers reachable by a dwarf. A shield snapshot and local WorldStatic sweeps identify shield edges. A center connected to a verified outside edge qualifies on the same attempt. The final retry can project candidate points around the raw stock midpoint `C`, within the stock `R + 30 m` radius and at least 25 m from `C`. It can reuse the selected point as both the projected reference and the final center. The probes cover a fixed set of directions and can miss suitable surfaces between them.
- `QueueTelemetry.cpp` and `QueueGateways.asm` observe factory preparation, success and native removal without changing enemy budgets, capacities or retries after dispatch. `at_capacity` is a snapshot of due requests whose category is full. It can fall when the stock queue makes room.
- `Chat.cpp` posts recovery outcomes through the local stock messaging subsystem. Its binding validates independently, so recovery and file diagnostics can continue if the chat route is unavailable.
- Retry timing uses up to 12 unblocked game seconds and 13 total attempts, with a one-second retry interval. At the deadline an unblocked stock tick runs the final attempt. Valid downed dwarves may act as anchors when the entire team is down and the stock wave manager is still active.

Any new game profile needs fresh ABI and native flow verification. The test release has offline checks and awaits gameplay acceptance.

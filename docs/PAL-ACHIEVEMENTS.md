# MSR PAL achievement compatibility work

**This is an offline diagnostic build, not working online achievement support.**
The requested [MSR RetroAchievements set](https://retroachievements.org/game/343)
currently has 76 achievements. Its [supported-hash list](https://retroachievements.org/game/343/hashes)
lists USA Rev A only. This port uses Europe PAL V1.009. No US identity is substituted
and no copy of that set is submitted as a Recomp Achievements set.

## Verified PAL identification

| Item | Value |
| --- | --- |
| Edition | Europe PAL V1.009, MK-5102250 |
| RetroAchievements fingerprint | `4c91d52e40c5eb0aab5897e2c392eac2` |
| Original boot executable SHA-1 | `f3696894ddc82202a3aef3ac2fec1d473f7be4ff` |
| Original MSR.BIN main module SHA-1 | `f2719ea2a53f72720225e7ddd5b4bf35d83e232a` |
| Known supported USA Rev A fingerprint (comparison only) | `ef0a51da3348792a9b8f5a2c805ea043` |

The PAL fingerprint was calculated from the owner's original CHD using rcheevos'
Dreamcast hash algorithm through dreamcomp's native disc reader. The stock rcheevos
GDI reader independently produced the same value from a locally extracted GDI.
The hashes are identifiers, not game data. On 2026-12-11, the read-only Connect API
lookup returned `{"Success":true,"GameID":0}` for the PAL fingerprint: unregistered.

## First regional address findings

The public Connect `codenotes2` endpoint returned 133 notes for Game 343 without
account access. The checker now independently scans named variable-registration
calls in the original disc's MSR.BIN: 52 registrations are resolved from actual
PC-relative string and variable operands, with strict call-target/pointer bounds.
The main module's SHA-1 also matches the owner's original extracted copy.
Three named correspondences with the current US code notes are confirmed:

| Named variable | Current set's US RAM offset | Port's PAL RAM offset |
| --- | --- | --- |
| Open all | `0x1AC1F4` | `0x1A7DB4` |
| Skip car challenge | `0x1AC1F8` | `0x1A7DB8` |
| Forced time of day | `0x1AC1FC` | `0x1A7DBC` |

All three pairs differ by `0x4440`. The PAL AutoCheat, CarCheat and ForceTimeOfDay
names/addresses are read directly from the original module; the first two are also
used in `port/src/msr.cpp` (`apply_cheats`). The US addresses come from the original set's
public code notes. This demonstrates a real regional layout difference, **not**
that every field can be relocated by one constant. No general relocation is
implemented. The actual 76 rule strings are still required for the set-wide audit.
Read-only note source: <https://retroachievements.org/dorequest.php?r=codenotes2&g=343>.

Reproduce the comparison (no account needed): save that code-note JSON response,
then run `Compare-MsrPalAnchors.ps1 -FingerprintReport pal-fingerprint.json
-CodeNotes msr-code-notes.json -OutputFile new-comparison.json`. It refuses the wrong
PAL module fingerprint or missing/ambiguous name evidence. The checked result is
included as `PAL-ANCHOR-COMPARISON.json`; it explicitly records zero original
achievement rules examined and does not claim full-set compatibility.

Reproduce without starting the game or connecting to any service:

```powershell
./msr-achievement-check.exe --disc 'C:/Your Backup/MSR.chd' --report pal-fingerprint.json
# Optional independent reader check, if you also have your own equivalent GDI:
./msr-achievement-check.exe --disc 'C:/Your Backup/MSR.chd' `
  --reference-gdi 'C:/Your Backup/MSR.gdi'
```

The tool checks the original PAL boot SHA-1 first. It reads original disc sectors,
not an HD texture pack, patched executable, or disc-file replacement mod. It never
extracts or distributes game files.

## Get the existing rules locally

Run **Export-MSR-Achievement-Rules.cmd**. Enter your RetroAchievements account in the
local credential prompt. The helper makes only two HTTPS Connect API requests:
`login2`, then `patch` for Game ID 343. No game session is started and no achievement
is submitted. Password and token are not written to disk or placed on a command line.
The export contains allowlisted game/rule fields only, under `private/MSR-343-rules.json`.
Do not send account passwords or API keys in chat.

For a sign-in-free startup/path check, run `Export-MSR-Achievement-Rules.cmd -CheckOnly`
or `powershell.exe -NoProfile -File ./Export-MsrAchievementRules.ps1 -CheckOnly`.
This only prints the resolved destination; it creates no data and contacts no service.
The Windows PowerShell empty-default-path issue reported during testing is corrected
both in the script and in the CMD entry point.

Sign-in now uses a game-specific Windows Forms dialog with a masked password field,
not `Get-Credential`. The CMD isolates Windows PowerShell's built-in module path to
avoid importing incompatible modules inherited from a PowerShell 7 host. The path
check also constructs and tests the invisible dialog and loads the HTTP command.
Real account export has now succeeded: 76 game achievements (662 points) plus one
zero-point service warning about Hardcore. The offline evaluator retains that
warning separately and never counts it as a gameplay achievement.

An existing emulator `PatchData` JSON cache with the same game ID can be used instead.
The ordinary Web API's `MemAddr` values are MD5 checksums, **not executable rules**;
those exports are rejected with an explanation. The Connect API export or emulator
cache contains the original condition strings. Keep downloaded rule exports private;
the repository and portable packaging exclude them.

If the real export fails, only sanitized errors are shown. The helper's request
flow has been tested with mocked responses and a real user-completed login/download.
Account entry remains the player's local action.

## Observe PAL memory offline

On a clean test installation with cheats and disc-file replacement mods disabled:

```powershell
./msr-recomp.exe --config ./game/msr.toml --disc 'C:/Your Backup/MSR.chd' `
  --window --no-launcher --set fps=60 `
  --settings ./private/settings.ini --vmu ./private/test-vmu.bin `
  --bindings ./private/bindings.ini `
  --ra-compat-rules ./private/MSR-343-rules.json `
  --ra-compat-report ./private/pal-observations.json
```

Create `private` before running. A separate VMU prevents testing from changing your
normal career save. Original conditions are evaluated once per guest vblank while
the PAL main module is loaded. RetroAchievements addresses `0x000000..0xFFFFFF`
read the corresponding bytes of Dreamcast RAM at physical `0x0C000000`; bounds and
overflow are checked. No guessed address offset, byte swapping or US-to-PAL memory
translation is used. Gameplay cheats or disc-file mods hold evaluation for the rest
of that diagnostic run; restart cleanly to resume vanilla testing. Soft resets
and backwards frame movement reset rule history; this is diagnostic observation,
not restoration of online achievement progress through rewind.

The tool records condition observations and invalid reads, **not online unlocks**.
It initializes no account, opens no service channel, changes no game RAM and never
marks PAL compatibility as verified. Already-true conditions wait for a live false
to true transition. Invalid memory cannot count as a successful condition.

A condition firing is not proof of correct PAL support. Every one of the original
76 requirements must be checked against actual gameplay, including false positives,
loading old saves, chapter transitions, car challenges and resets. Any region-specific
rule changes belong in a reviewed upstream set update. Do not edit the US set locally
and call it officially supported.

The owner's real export and first full-rule probe are now available. The response
contains 76 game achievements plus one service notice; 320 direct addresses are
inventoried, with 38 indirect-address rules and prior/delta reads in every game
rule. See [the first-pass audit and remaining limits](PAL-ORIGINAL-RULES-AUDIT.md).

## Next steps and upstream request

1. Export the real rules using your account and provide the export's local path.
2. Compare the original rule addresses with PAL variables and actual gameplay.
3. Review [PAL-ACHIEVEMENTS-REQUEST.md](PAL-ACHIEVEMENTS-REQUEST.md) with the set maintainer.
   It is a draft only; nothing has been sent.
4. Once PAL compatibility and hash registration are established, finish the SDK
   sign-in/status/list UI, in-game notices, cheat hold and rewind progress handling,
   then test real Softcore unlocks. Until then `retroachievements: true` is deliberately
   absent from the RecompLauncher manifest.

Existing installers remain unchanged. No online achievement feature is advertised
or released. Future support uses RetroAchievements Softcore and its original set;
those unlocks do not become Recomp Achievements points. A separate native Recomp
Achievements set would require its own design.

## Build and tests

`MSR_BUILD_ACHIEVEMENT_TOOLS=ON` (default) adds `msr-achievement-check`,
`msr-achievement-tests` and the opt-in game observer. Turn it OFF to exclude the
SDK/tools completely. The unmodified SDK is pinned under
`port/third_party/recomp-achievements`; licences and provenance are included.

```powershell
./msr-achievement-tests.exe '<fresh test directory>'
./tests/achievements/Test-RuleExport.ps1 -TestDirectory '<fresh export-test directory>'
./tests/achievements/Test-PalObserver.ps1 -BuildDirectory '<portable folder>' `
  -Disc '<your PAL CHD>' -TestDirectory '<fresh live-test directory>'
```

Native tests use synthetic rules only: bounded little-endian RAM reads, waiting
state, live transitions, rewind reset, invalid-rule rejection, checksum-only Web API
rejection and both cache/export collection formats. Export tests mock sign-in/patch
and verify credential exclusion and sanitized failures. Upstream SDK mock-server
`test_ra` and `test_rules` also pass. Windows x64 only; Linux/Proton are untested.

Offline compatibility tools: **Powered by RetroAchievements (retroachievements.org)**.
Integration reference: <https://github.com/elripalda/RecompAchievements/blob/main/docs/retroachievements.md>.

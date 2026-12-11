# PAL achievement compatibility validation

Checked 2026-12-11. Windows x64 only. No public release, upstream request or
achievement submission was made.

## Disc identity

- Native dreamcomp CHD reader + rcheevos Dreamcast hashing:
  `4c91d52e40c5eb0aab5897e2c392eac2`.
- Stock rcheevos GDI hashing of the same original PAL disc: identical.
- Boot SHA-1 matches the existing PAL V1.009 runtime requirement; product/version
  read as MK-5102250 / V1.009. No extracted binaries are bundled.
- Original main-module SHA-1 is `f2719ea2a53f72720225e7ddd5b4bf35d83e232a`.
  The checker reads MSR.BIN from the original disc and resolves 52 named variable
  registrations from their PC-relative operands. An independent local parser
  agrees on all 52 names/addresses; the module hash matches the original extract.
- The live read-only RA Connect `gameid` query returned
  `{"Success":true,"GameID":0}` for this PAL hash. The public supported-copy page
  lists only USA Rev A. PAL remains unregistered and unverified.
- Missing disc is refused cleanly. The checker uses original disc sectors and
  explicitly checks the PAL boot executable before reporting a fingerprint.

## Builds and tests

- Official pinned SDK builds with RetroAchievements enabled. Upstream `test_ra`
  and `test_rules` pass using their mock server/synthetic memory. This verifies
  library capabilities, not an actual MSR account login or real achievement unlock.
- MSVC 2022 Release builds `msr-achievement-check`, `msr-achievement-tests` and
  `msr_boot` successfully. No new warnings remain in the compatibility sources.
- Native offline unit tests pass: bounded little-endian Dreamcast RAM offsets,
  startup waiting state, live transitions, rewind reset, invalid-rule/other-game
  rejection, export/cache formats and refusal of checksum-only Web API data.
- `Test-RuleExport.ps1` passes under PowerShell 7 and Windows PowerShell 5.1.
  Mocked requests are exactly `login2`, then read-only `patch` for Game 343;
  credentials are excluded from output and upstream failure details are sanitized.
- The reported empty-`PSScriptRoot` startup error is fixed: default paths are now
  resolved after parameter binding; the CMD also passes its output path explicitly
  and preserves failure exit codes. Regression tests exercise actual Windows
  PowerShell `-File` and CMD startup, default output, spaces and brackets, without
  network/sign-in. All existing local diagnostic folders and ZIP helper entries
  were updated and SHA-256 sidecars regenerated.
- `Test-PalObserver.ps1` passes with the final binary. Baseline, offline observer
  and configured-cheat runs stop at 1,000 guest frames, using separate new VMUs.
  The observer evaluates 653 frames of loaded PAL main RAM with zero invalid reads;
  configured cheats hold all evaluation (zero frames). Baseline and observer end
  with identical guest cycles, frame count and PC. Report paths follow `--settings`.
  These live tests use **one synthetic condition**, not the original 76-rule set.
- The existing RecompLauncher integration suite passes with the SDK-linked build:
  CHD/GDI startup, Desktop/Big Picture overrides, ultrawide/rewind startup, VMU
  preservation, logs/cache/captures, legacy paths and portable ZIP allowlist audit.

## Outstanding dependencies

The public `codenotes2` response contains 133 notes. Three named US variables differ
from this port's independently identified PAL variables by `0x4440`: open all
(`1AC1F4` vs `1A7DB4`), skip car challenge (`1AC1F8` vs `1A7DB8`) and forced time
of day (`1AC1FC` vs `1A7DBC`). `Compare-MsrPalAnchors.ps1` reproduces these three
pairs under PowerShell 7/5.1 and refuses wrong module hashes or missing notes.
The diagnostic observer now also holds when PAL's time override is active. These are
initial regional anchors, not a universal mapping or verification of actual rules.

The user-completed account export now succeeds with the corrected helper. The
response contains 76 actual achievements totaling 662 points, plus service warning
101000001 (zero points, not a game achievement). No password/API key was requested
in chat, no token is persisted and the helper submits no unlocks. The private rule
export is excluded from Git and every distribution archive.

The reported `Get-Credential` module failure is also fixed. A Windows Forms dialog
now gathers the credentials without that cmdlet. The helper process uses its own
Windows PowerShell modules, avoiding the reproduced inherited-module type conflict.
Tests under PowerShell 7/5.1 construct the real invisible dialog, check masking,
Cancel, empty-input rejection and the Sign In click handler. A real Windows
PowerShell HTTPS request to the read-only public game lookup endpoint passes.

The first original-rule run parses all imported conditions and evaluates 3,653 PAL
frames with zero invalid reads. The extended run covers 7,653 loaded-module frames
and inventories 320 direct references from the parser. Only the zero-point service
warning triggers; no actual game achievement fires. This is a startup/scripted-flow
test, not requirement validation. See [the full first-pass audit](PAL-ORIGINAL-RULES-AUDIT.md).

The set-wide PAL/US condition comparison and validation of all 76 requirements have
**not** been performed. A condition observation is not a compatibility certification.
An isolated two-card layout comparison now distinguishes PAL chapter count
(`0x181CA4`, 0 versus 23) and garage-slot-1 occupancy (`0x181FF4`, 0 versus 1).
The positive card is a modified development fixture, not legitimate achievement
evidence. See the audit for byte-match counts and remaining limits.
The next trace pass correlates 12 inspected screenshots with exact guest-frame
state intervals: PAL menu pair `0x537C4C/0x537C70` distinguishes mode selection,
load selection (11/23), Home and Garage. PAL `0x537C72` changes from 100 in menus
to 10 in an actual normal-card drive; all US counterparts stay zero. The 44
AddAddress clauses across 38 rules all scale the garage-selection index by 64;
they do not read moving vehicle-object pointers. Nonzero PAL index and finish
conditions still need validation. The opt-in trace also passes the unchanged
baseline execution test.
The upstream inquiry is prepared in `PAL-ACHIEVEMENTS-REQUEST.md` but has not been
sent. Any supported-hash registration and upstream set changes require the set
maintainer's involvement and actual gameplay validation.

Online game sign-in/status/list UI, notices and rewind progress serialization are
not enabled yet. `retroachievements: true` remains absent from the launcher
manifest. Native Recomp Achievements are also not implemented by these tools.

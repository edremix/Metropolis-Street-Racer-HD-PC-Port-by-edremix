# Original MSR rules: first PAL audit

Checked 2026-12-11. This report contains technical counts only, no account details,
game bytes or copied condition strings. The original export remains private.

## Completed

- The corrected Windows sign-in dialog and authenticated read-only rule download
  worked with the owner's local input. No password/token was saved, supplied on a
  command line or sent through chat.
- The response contains **76 game achievements, 662 points**, plus zero-point
  service warning 101000001 about Hardcore support. That warning is retained but
  classified separately; it never counts as gameplay progress. The client identity
  is not changed to impersonate another emulator.
- All original condition strings parse unchanged with the pinned rcheevos runtime.
- The parser reports **320 distinct direct RAM references**. This inventory comes
  from rcheevos, not a regular-expression guess. Computed indirect target addresses
  are not included in that static count.
- **38 rules use indirect addressing**, and all 76 use delta/prior-state reads.
  These latter counts are lexical feature checks of the original strings, not a
  certification of every indexed field or history condition.
- A separate test VMU and scripted 8,000-frame run evaluate the originals during
  **7,653 loaded-PAL-module frames**, with **zero invalid memory reads**. Only the
  service warning fires; no game achievement is reported or submitted.

## What this does not establish

This was a bounded startup/menu/scripted-flow probe, not a playthrough that earns
the 76 requirements. Zero game-condition hits here are not proof that the rules
fail; zero invalid reads are not proof that they observe the correct PAL fields.
**No achievement requirement is certified as PAL-compatible yet.**

The three independently identified regional debug anchors differ by `0x4440`,
but none of those three addresses is directly referenced by the actual set.
They demonstrate a regional layout difference and cannot validate the gameplay
variables.

## Controlled profile layout comparison

Two isolated, copied VMUs were run with identical input, clock and 5,500-frame
limits. The second card is a modified development fixture, used only for layout
evidence, never as evidence of legitimately earned progress. No rules were
evaluated or unlocks submitted during this comparison.

The saved `MSRSINGL.SAV` payload has 33,796 bytes. At PAL RAM offset `0x181C04`,
the baseline matches 33,792 bytes, including all 5,907 nonzero payload bytes.
The modified fixture matches 33,242 bytes, including 6,208 of 6,759 nonzero bytes.
These are loaded-profile observations; live state can differ from the saved copy.

| Field | US code-note offset | PAL observed offset | Baseline save/RAM | Modified save/RAM | US address in PAL |
|---|---|---|---|---|---|
| Chapters unlocked | `0x1860E4` | `0x181CA4` | 0 / 0 | 23 / 23 | 0 in both |
| Garage slot 1 occupied | `0x186434` | `0x181FF4` | 0 / 0 | 1 / 1 | 0 in both |

Both pairs differ by `0x4440`, now supported by positive and negative saved-profile
values. The neighboring car-ID field stays zero in both fixtures, so that field
has no distinguishing positive case yet. This does not establish menu/race state,
indexed-field behavior, transitions, or a complete achievement requirement. Original
rules still read their original addresses; no translation is applied. A repeat at
5,600 guest frames gives identical profile comparison counts and scalar values.
A separate modified-fixture run visually confirms the Home menu at presented
frame 5,000; its private screenshot is not included in the repository.

The opt-in `--ra-compat-ram-snapshot FILE` diagnostic writes only the 16 MiB guest
RAM at shutdown and refuses an existing output path. Snapshots contain original
game data and potentially profile information: keep them private and outside
distribution archives. The observer test verifies snapshot size and the PAL module
guard, with unchanged baseline guest execution. Normal startup writes no snapshot.

## Menu and driving state observations

An opt-in `--ra-compat-state-trace FILE` records numeric changes at eight fixed
addresses only, after the PAL module guard passes. It uses no account, network or
RAM writes. Existing output paths are refused; recording is capped at 20,000 rows.
The regular observer comparison passes with tracing enabled: 653 evaluated frames,
zero invalid reads and identical baseline guest cycles, frame count and PC.

Twelve privately inspected screenshots are matched to stable trace intervals by
the native screenshot log's **guest** frame numbers, rather than assuming that
presented frames equal guest frames. The three 16-bit PAL offsets `0x537C4C`,
`0x537C70`, `0x537C72` correspond to US code-note offsets `0x53C08C`, `0x53C0B0`,
`0x53C0B2` in the following observed states:

| Visible screen | PAL values, in that order | Evidence |
|---|---|---|
| Game Mode Select | 2, 9, 100 | Normal and modified copied cards, guest frame 3,382 |
| Single Player Game / load selection | 11, 23, 100 | Both cards, guest frame 4,432 |
| Home | 7, 20, 100 | Both cards, guest frame 4,932 |
| Your Garage | 6, 21, 100 | Modified card, guest frames 5,432 and 7,532 |
| Drive Car? | 3, 12, 100 | Modified card, guest frame 5,832 |
| Car challenge introduction | 1, 6, 100 | Normal card, guest frame 7,532 |
| Driving / car challenge | 0, 0, 10 | Normal card, guest frames 10,532 and 12,032 |

The normal card reaches driving at guest frame 7,847, where the third field
changes from 100 to 10. The corresponding US addresses remain zero throughout
all three runs. This supports the regional menu and menu-versus-driving mapping,
including the original set's load-screen guard pair 11/23. It does not certify
every menu state or a race-result/finish condition. The modified card contributes
layout evidence only. Raw RAM, VMUs and screenshots stay private.

## Indirect-address clarification

The original strings contain 44 AddAddress operations across 38 game rules.
Every one reads the same 32-bit garage-selection index at US offset `0x186424`
and multiplies it by 64 to select a garage row. These particular indirect
accesses are **scaled array indices**, not moving vehicle-object pointers.
The source/operator inventory is a lexical check of all original AddAddress
clauses; actual nonzero-index PAL behavior is still unverified. A corresponding
PAL index at `0x181FE4` is only a candidate while the observed index stays zero.

Of the 320 direct addresses, 69 have an exact-address entry in the public code
notes. Other references may be fields inside documented structures; their absence
as individual note entries does not make them invalid. In particular, indirect
rules cannot safely be ported by subtracting one constant from every literal:
the garage-row stride and other constants must remain unchanged, while absolute
RAM references need their own evidence.

The genuine PAL fingerprint still resolves to GameID 0. No US hash is substituted,
no memory is remapped, and no condition is rewritten locally to force a match.
The game does not yet expose online account/list/notices or rewind-state handling;
`retroachievements: true` remains absent from its launcher manifest.

## Next validation work

1. Extend the observed profile/menu mapping to nonzero garage indices, indexed
   fields, race counters and finish states, using positive and negative gameplay
   cases and the maintainer's code notes.
2. Verify each requirement, including load/reset/history/index behavior. Preserve
   rule progress correctly with rewind before enabling an online client.
3. Coordinate any regional rule support and PAL hash registration with the original
   set maintainer. The [inquiry draft](PAL-ACHIEVEMENTS-REQUEST.md) is prepared but
   has not been sent. Tests remain offline and submit no unlocks.

Machine-readable counts: [PAL-ORIGINAL-RULES-AUDIT.json](PAL-ORIGINAL-RULES-AUDIT.json).
Set: <https://retroachievements.org/game/343>.

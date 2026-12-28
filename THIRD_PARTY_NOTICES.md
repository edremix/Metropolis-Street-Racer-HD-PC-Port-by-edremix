# Third-party notices

| Component | Where | Licence | Notes |
|---|---|---|---|
| RecompAchievements SDK | `port/third_party/recomp-achievements` | Recomp Achievements License 1.0; GPL game provision | Pinned commit and permitted game usage in its `PROVENANCE.md`; offline PAL compatibility tools only at present |
| rcheevos / cJSON | vendored within the above SDK | MIT | Disc fingerprinting and original-rule evaluation / JSON; both licence files retained |
| dreamcomp | `framework/` | GPL-2.0 | Pinned upstream snapshot and source history are documented in [SOURCE-PROVENANCE-1.5.3.md](docs/SOURCE-PROVENANCE-1.5.3.md); see `framework/LICENSE` |
| dream-recomp | `framework/engine/` | GPL-2.0 | Upstream engine within dreamcomp; see `framework/engine/LICENSE` and the pinned upstream engine-change log linked from the provenance document |
| Flycast (portions, via dream-recomp) | `framework/engine/` | GPL-2.0 | flyinghead and contributors; see the engine's ADR 1 in the pinned upstream source |
| libchdr | `framework/engine/third_party/libchdr/` | BSD-3-Clause | rtissera; source and `LICENSE.txt` are present. The flattened source copy does not preserve the original submodule object SHA; see the provenance gap below |
| toml++ | `framework/engine/third_party/tomlplusplus/` | MIT | Mark Gillard; licence file retained |
| doctest | `framework/engine/third_party/doctest/` | MIT | engine tests only; licence file retained |
| SDL3 | fetched to `.deps/`, not committed | zlib | libsdl.org; shipped as SDL3.dll in Windows packages |
| RmlUi 6.3 | fetched at configure time (`framework/cmake/DreamcompFrontend.cmake`), not committed | MIT | Michael R. P. Ragazzon and contributors; the launcher UI, statically linked, incl. its SDL3 platform/renderer backends |
| FreeType 2.14.3 | fetched at configure time (`framework/cmake/DreamcompFrontend.cmake`), not committed | FTL or GPL-2.0 (dual) | The FreeType Project; used under GPL-2.0 (or FTL); statically linked into the launcher |
| Inter 4.1 | downloaded at configure time (SHA-256 checked), shipped in `<exe dir>/frontend/fonts/` | SIL OFL 1.1 | Rasmus Andersson; licence shipped as `Inter-LICENSE.txt` |
| PromptFont 1.10 | downloaded at configure time (SHA-256 checked), shipped in `<exe dir>/frontend/fonts/` | SIL OFL 1.1 | Yukari "Shinmera" Hafner; controller prompt glyphs; licence shipped as `PromptFont-LICENSE.txt` |
| Vulkan loader | system | Apache-2.0 | |
| Widescreen values for some titles | port sources | — | facts taken from Flycast's `core/cheats.cpp` table (GPL-2.0), credited at the use site |

Rewind history policy adapts Hollycast RewindBuffer (Hollycast Authors, GPL-2.0-or-later). Notices and COPYING are retained under tests/rewind; compression uses the framework's bundled miniz.

This inventory records the notices found in the repository and release payload. It does not claim that every pre-publication framework change has a reconstructed patch file. The missing patch-history and flattened-libchdr revision details are explicitly recorded in [the source provenance review](docs/SOURCE-PROVENANCE-1.5.3.md).

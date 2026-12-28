# MSR HD 1.5.3 source provenance and asset record

## Upstream and local history

The framework source is based on [cherryduck/dreamcomp commit `2f7b7c333e1600ba70c506b86ae1789edf8d5447`](https://github.com/cherryduck/dreamcomp/commit/2f7b7c333e1600ba70c506b86ae1789edf8d5447). That upstream commit identifies dream-recomp as the source of its `engine/` subtree and points to its [engine change log at the same pinned revision](https://github.com/cherryduck/dreamcomp/blob/2f7b7c333e1600ba70c506b86ae1789edf8d5447/docs/engine-changes.md). The local project stores the snapshot under `framework/`.

The first public source snapshot in this repository is commit [`5e27a10fbb0564fbe8367ee89538daee7783b871`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/5e27a10fbb0564fbe8367ee89538daee7783b871). Notable subsequent project commits include [`98a10a5d680c461aeb61116bfacf4f79ddb1ad6c`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/98a10a5d680c461aeb61116bfacf4f79ddb1ad6c) (rewind), [`a06d507f9395115abf51a33d66e1716c97b54d99`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/a06d507f9395115abf51a33d66e1716c97b54d99) (RecompLauncher and offline PAL tools), [`e1444a309341929f8bfc00ddb0488ebde9c8e6b8`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/e1444a309341929f8bfc00ddb0488ebde9c8e6b8) (portable mode and HD packs), [`1ca229697c7ecedfaa529af7e6fe22808462321d`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/1ca229697c7ecedfaa529af7e6fe22808462321d) (renderer settings), [`f83dab8af882e5b4ce46136cc18a65db9dba838f`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/f83dab8af882e5b4ce46136cc18a65db9dba838f) (vehicle texture cache), [`8c5b1ebf282bf7bc50fc2ef2b25ca4708c8b0f46`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/8c5b1ebf282bf7bc50fc2ef2b25ca4708c8b0f46) (audio stability), and [`19ff21cd3cdd430a1a67cf2e5c503bd564bff544`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/19ff21cd3cdd430a1a67cf2e5c503bd564bff544) (startup diagnostics and package verification). The chain ends at the 1.5.3 tag commit [`3241526970159aba74b411db17b0f5de661bfe6e`](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/commit/3241526970159aba74b411db17b0f5de661bfe6e). Release 1.5.3 adds guarded resume diagnostics, a package identity verifier, test sources, updated documentation, and a small installer wording update.

## Audit limits that remain

- The pre-publication framework snapshot is tracked as ordinary files, not as a Git subtree with its complete upstream history. A line-by-line generated patch from the pinned upstream tree to the initial public snapshot has not been preserved. The GitHub commit links above document the known endpoints and local project history, but they are not a complete reconstructed patch series.
- The upstream `.gitmodules` file names libchdr's repository, and the source and BSD-3-Clause licence are present at `framework/engine/third_party/libchdr/`. The flattened copy in this project does not retain the original libchdr gitlink SHA. That exact dependency revision therefore remains unverified.
- The notices in `THIRD_PARTY_NOTICES.md` and the vendored licence files are inventoried, but this is not a legal opinion about rights in original MSR artwork or in the pre-publication framework snapshot. The game image and save data are not included in the repository or release packages.
- The review diff from the latest base commit contains only C++/Python/PowerShell source and Markdown documentation. It adds no extracted game binaries, disc image, save data, original art, or memory dumps. Diagnostic guest addresses are technical metadata and do not contain the original instructions.

## Release asset mapping

The canonical public release is [MSR HD v1.5.3](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/releases/tag/v1.5.3), tagged at commit `3241526970159aba74b411db17b0f5de661bfe6e`.

| Published asset | Version | SHA-256 |
|---|---:|---|
| `MSR-HD-1.5.3-Windows-x64.zip` | 1.5.3 | `e8f929d5e3d4a27bae1cca0819d9fc45b5f4fd56c9e79ce4621d94dc57175aaf` |
| `MSR-HD-1.5.3-NO-ROM-Setup.zip` | 1.5.3 | `0498b58ca3a768170067c41a15ed26cf7ba47c684ff32cc1f4eb656678149dfd` |
| `MSR-HD-1.5.3-Source.zip` | 1.5.3 | `843c0768019898d18f5285123a87d4891de6323e6fba560d1c1ea082d2b99b1d` |

These are the values in the release sidecars and the staged release files. The staged source ZIP contains the 718 tracked files at the clean v1.5.3 release source tree; a comparison found no content differences after normalizing CRLF/LF line endings. The package verifier also confirmed that each Windows package contains the fresh-build executable. This review document is a post-release documentation addition and is not part of the existing 1.5.3 Source ZIP. A hosted asset download was not repeated for this audit, so the hashes above have not been independently recomputed from GitHub's download endpoint.

## Validation record

- ROM-free component tests: 8 package-verifier tests and 1 guarded-resume ABI test passed in the previous documented run. They could not be rerun in this review session because no Python interpreter is installed.
- Fresh Windows Release build: `msr_boot` and `msr_controller_service` built successfully.
- Exact packaged executable plus the owner's supported PAL V1.009 CHD: automated Start at frame 240 reached the 1,200-frame limit with exit code 0, no `fault`, and zero untranslated call targets. A separate manual package run continued for about 192 guest seconds and closed normally.
- Those runs logged one nonfatal unmapped write at `0x8bfff1c0`. They did not reproduce the reported return failure. No universal fix claim is made.

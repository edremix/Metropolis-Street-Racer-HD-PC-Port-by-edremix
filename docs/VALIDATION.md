# Validation scope

The public runtime uses the approved native executable, SHA-256 **16d39d15d125e9ade4ff517dfd3a84ed960c161261032b834a71036a8906eb98**. It was checked to 12,000 frames using only the supported user-supplied CHD and the game configuration, with no extracted boot/overlay BINs present. The route reached garage/showroom and a race; there were zero missing translated call targets.

Independent 1920x1080 and 3840x1080 captures use all three HD packs, AF16, SSAA disabled and isolated test VMUs. No user's existing save is used or included in this repository.

Earlier checks include 98 plate fixtures, 13 renderer tests / 1,522 assertions, 512 menu-asset checks, all eight enhancement-toggle combinations and stable bright glyph cores across 12 native menu captures. Source coverage includes all 54 vehicle model families; native visual sampling included Fiat barchetta, Mazda MX-5 and MG F, plus Mirror.

The known early frame-87 invalid access remains logged. Its absence is not claimed. Audio and all routes have not been independently exhaustively verified; user feedback reports normal use working well. A full career finish and multiplayer coverage are not claimed.

1.1.0: the cleaned source snapshot's native regression harness was compiled and all three CTest targets passed (70 checkpoint cases, 11,875 assertions) against the existing validated dependency libraries and synthetic fixtures. This is not a clean-machine full game rebuild. Additional rewind/performance evidence is in rewind-tests/.

#pragma once
#include "dream/render/png.h"
namespace dream::render {
// Reconstruct the native plate's exact text silhouette; no OCR or rewritten labels.
bool make_hd_plate(const std::vector<std::uint32_t>& pixels,unsigned width,unsigned height,png::Image& out);
}

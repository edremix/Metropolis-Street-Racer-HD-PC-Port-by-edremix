// See texture_cache.h.
#include "dream/render/vk/texture_cache.h"
#include <iterator>

#include "dream/render/png.h"
#include "dream/render/mip_chain.h"

#include <cstdlib>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

#include "dream/render/tsp.h"

namespace dream::render::vk {

namespace {

constexpr std::uint32_t kMaxTextures = 2048;

// Repeat and mirror only describe what happens outside the unit square. A polygon that never goes
// there cannot tell them apart from clamping at the guest's own resolution, and above it clamping
// is the only one that does not fetch the far edge of the texture for the outermost half-texel.
VkSamplerAddressMode address_mode(bool clamp, bool flip, bool tiled) {
    if (clamp || !tiled)
        return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    return flip ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT : VK_SAMPLER_ADDRESS_MODE_REPEAT;
}

}  // namespace

TextureCache::~TextureCache() {
    destroy();
}

bool TextureCache::create(Context& ctx, VkDescriptorSetLayout layout) {
    ctx_ = &ctx;
    layout_ = layout;
    VkDescriptorPoolSize size{};
    size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    size.descriptorCount = kMaxTextures;
    VkDescriptorPoolCreateInfo dpci{};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = kMaxTextures;
    dpci.poolSizeCount = 1;
    dpci.pPoolSizes = &size;
    dpci.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    if (vkCreateDescriptorPool(ctx.device(), &dpci, nullptr, &pool_) != VK_SUCCESS) {
        error_ = "vkCreateDescriptorPool failed";
        return false;
    }
    return true;
}

void TextureCache::set_memory(const std::uint8_t* vram, std::size_t vram_size,
                              const std::uint32_t* palette_ram, PaletteFormat palette_format) {
    vram_ = vram;
    vram_size_ = vram_size;
    if (palette_ram)
        unpack_palette(palette_ram, palette_format, palette_);
    rehash_banks();
    invalidate();
}

void TextureCache::rehash_banks() {
    for (unsigned b = 0; b < 64; ++b) {
        std::uint64_t h = 0xCBF29CE484222325ull;
        for (unsigned i = 0; i < 16; ++i) h = (h ^ palette_[b * 16 + i]) * 0x100000001B3ull;
        bank_hash_[b] = h;
    }
}

void TextureCache::free_retired(bool all) {
    std::size_t keep = 0;
    for (std::size_t i = 0; i < retired_.size(); ++i) {
        if (all || retired_[i].first + kStageSlots < frame_)
            free_entry(retired_[i].second);
        else if (keep != i)
            retired_[keep++] = std::move(retired_[i]);
        else
            ++keep;
    }
    retired_.resize(keep);
}

void TextureCache::begin_frame() {
    ++frame_;
    hd_upgrades_this_frame_ = 0;
    stage_slot_ = (stage_slot_ + 1) % kStageSlots;
    stage_used_ = 0;
    free_retired(false);
    // Leave headroom under the pool (kMaxTextures descriptor sets) for one frame's new textures.
    constexpr std::size_t kHigh = 1536, kLow = 1024;
    if (entries_.size() < kHigh || !ctx_ || !ctx_->device())
        return;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> age;  // last_frame, key
    age.reserve(entries_.size());
    for (const auto& [key, e] : entries_) age.emplace_back(e.last_frame, key);
    std::sort(age.begin(), age.end());
    for (std::size_t i = 0; i < age.size() && entries_.size() > kLow; ++i) {
        if (age[i].first >= frame_ - 1)
            break;  // used by the render that just finished or this one: keep
        auto it = entries_.find(age[i].second);
        free_entry(it->second);
        entries_.erase(it);
        ++evicted;
    }
}

void TextureCache::invalidate() {
    if (!ctx_ || !ctx_->device())
        return;
    vkDeviceWaitIdle(ctx_->device());
    for (auto& [key, e] : entries_) free_entry(e);
    entries_.clear();
    free_retired(true);
}

void TextureCache::free_entry(Entry& e) {
    if (e.set)
        vkFreeDescriptorSets(ctx_->device(), pool_, 1, &e.set);
    if (e.owns_image) {
        if (e.view)
            vkDestroyImageView(ctx_->device(), e.view, nullptr);
        if (e.image)
            vkDestroyImage(ctx_->device(), e.image, nullptr);
        if (e.vehicle_gpu_pooled)
            release_vehicle_gpu_memory(e);
        else if (e.memory)
            vkFreeMemory(ctx_->device(), e.memory, nullptr);
    }
    e.staging.destroy();
}

VkDeviceSize TextureCache::mip_upload_bytes(std::uint32_t width,std::uint32_t height) const {
    VkDeviceSize total=0;
    while(true) {
        total+=(static_cast<VkDeviceSize>(width)*height*4+15u)&~VkDeviceSize{15};
        if(width==1 && height==1)break;
        width=std::max(1u,width>>1);height=std::max(1u,height>>1);
    }
    return total;
}

bool TextureCache::prepare_vehicle_gpu_pool() {
    if (vehicle_gpu_pool_)
        return true;
    if (vehicle_gpu_pool_attempted_)
        return false;
    vehicle_gpu_pool_attempted_ = true;
    if (!ctx_ || !ctx_->device())
        return false;

    // Match the image format, tiling and usage used by upload(). The tiny probe
    // supplies a compatible memory type before any car is selected.
    VkImageCreateInfo image_info{};
    image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image_info.imageType = VK_IMAGE_TYPE_2D;
    image_info.format = VK_FORMAT_R8G8B8A8_UNORM;
    image_info.extent = {1, 1, 1};
    image_info.mipLevels = 1;
    image_info.arrayLayers = 1;
    image_info.samples = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkImage probe = VK_NULL_HANDLE;
    if (vkCreateImage(ctx_->device(), &image_info, nullptr, &probe) != VK_SUCCESS)
        return false;
    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(ctx_->device(), probe, &requirements);
    vkDestroyImage(ctx_->device(), probe, nullptr);

    const std::uint32_t type = find_memory_type(
        ctx_->physical_device(), requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == UINT32_MAX)
        return false;

    VkMemoryAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocation.allocationSize = kVehicleGpuPoolBytes;
    allocation.memoryTypeIndex = type;
    if (vkAllocateMemory(ctx_->device(), &allocation, nullptr, &vehicle_gpu_pool_) != VK_SUCCESS)
        return false;

    vehicle_gpu_pool_size_ = kVehicleGpuPoolBytes;
    vehicle_gpu_pool_type_ = type;
    vehicle_gpu_free_.push_back({0, vehicle_gpu_pool_size_});
    return true;
}

bool TextureCache::allocate_vehicle_gpu_memory(Entry& entry,
                                               const VkMemoryRequirements& requirements) {
    if (!vehicle_gpu_pool_ && !prepare_vehicle_gpu_pool())
        return false;
    if (!(requirements.memoryTypeBits & (1u << vehicle_gpu_pool_type_)))
        return false;

    const VkDeviceSize alignment = std::max<VkDeviceSize>(requirements.alignment, 1);
    for (std::size_t index = 0; index < vehicle_gpu_free_.size(); ++index) {
        const auto range = vehicle_gpu_free_[index];
        const VkDeviceSize remainder = range.offset % alignment;
        const VkDeviceSize offset = remainder ? range.offset + (alignment - remainder) : range.offset;
        if (offset < range.offset || offset - range.offset > range.size)
            continue;
        const VkDeviceSize prefix = offset - range.offset;
        if (requirements.size > range.size - prefix)
            continue;

        const VkDeviceSize suffix_offset = offset + requirements.size;
        const VkDeviceSize suffix = range.size - prefix - requirements.size;
        vehicle_gpu_free_.erase(vehicle_gpu_free_.begin() + static_cast<std::ptrdiff_t>(index));
        if (prefix)
            vehicle_gpu_free_.push_back({range.offset, prefix});
        if (suffix)
            vehicle_gpu_free_.push_back({suffix_offset, suffix});

        entry.memory = vehicle_gpu_pool_;
        entry.vehicle_gpu_offset = offset;
        entry.vehicle_gpu_pooled = true;
        entry.gpu_bytes = requirements.size;
        return true;
    }
    return false;
}

void TextureCache::release_vehicle_gpu_memory(Entry& entry) {
    if (!entry.vehicle_gpu_pooled)
        return;
    vehicle_gpu_free_.push_back({entry.vehicle_gpu_offset, entry.gpu_bytes});
    coalesce_vehicle_gpu_free_ranges();
    entry.memory = VK_NULL_HANDLE;
    entry.vehicle_gpu_offset = 0;
    entry.vehicle_gpu_pooled = false;
    entry.gpu_bytes = 0;
}

void TextureCache::coalesce_vehicle_gpu_free_ranges() {
    std::sort(vehicle_gpu_free_.begin(), vehicle_gpu_free_.end(),
              [](const auto& a, const auto& b) { return a.offset < b.offset; });
    std::size_t out = 0;
    for (const auto& range : vehicle_gpu_free_) {
        if (!range.size)
            continue;
        if (out && vehicle_gpu_free_[out - 1].offset + vehicle_gpu_free_[out - 1].size == range.offset)
            vehicle_gpu_free_[out - 1].size += range.size;
        else
            vehicle_gpu_free_[out++] = range;
    }
    vehicle_gpu_free_.resize(out);
}

void TextureCache::preload_visible_vehicle_images(VkCommandBuffer cmd) {
    if(!ctx_ || !ctx_->device() || !vehicles_.active())return;
    constexpr VkDeviceSize total_budget=32u*1024u*1024u;
    constexpr VkDeviceSize frame_budget=4u*1024u*1024u;
    VkDeviceSize uploaded_this_frame=0;
    for(auto it=vehicle_gpu_pending_.begin();it!=vehicle_gpu_pending_.end();) {
        if(vehicle_gpu_.find(it->hash)!=vehicle_gpu_.end()) {it=vehicle_gpu_pending_.erase(it);continue;}
        const auto* image=vehicles_.loaded_static(it->hash);
        if(!image) {it=vehicle_gpu_pending_.erase(it);continue;}
        const VkDeviceSize estimate=mip_upload_bytes(image->width,image->height)+65536u;
        if(estimate>frame_budget) {it=vehicle_gpu_pending_.erase(it);continue;}
        if(uploaded_this_frame+estimate>frame_budget)break;
        if(vehicle_gpu_bytes_+estimate>total_budget) {
            // Reclaim the least recently used car material. Frame boundaries are
            // fenced by the renderer before prepare(), so these images are idle.
            auto oldest=vehicle_gpu_.end();
            for(auto candidate=vehicle_gpu_.begin();candidate!=vehicle_gpu_.end();++candidate)
            if(candidate->second.last_frame<frame_ &&
               (oldest==vehicle_gpu_.end() || candidate->second.last_frame<oldest->second.last_frame))
                    oldest=candidate;
            if(oldest==vehicle_gpu_.end())break;
            const auto old_hash=oldest->first;
            for(auto texture=entries_.begin();texture!=entries_.end();) {
                if(texture->second.shared_vehicle_hash==old_hash) {
                    free_entry(texture->second);
                    texture=entries_.erase(texture);
                } else ++texture;
            }
            vehicle_gpu_bytes_-=oldest->second.gpu_bytes;
            free_entry(oldest->second);
            vehicle_gpu_.erase(oldest);
            continue;
        }
        auto mips=make_mip_chain(image->pixels,image->width,image->height,stable_filter_);
        Entry entry;
        entry.info.width=image->width;entry.info.height=image->height;entry.last_frame=frame_;
        if(!upload(cmd,entry,image->pixels,image->width,image->height,mips.empty()?nullptr:&mips,true)) {
            retired_.emplace_back(frame_,std::move(entry));
            it=vehicle_gpu_pending_.erase(it);
            continue;
        }
        vehicle_gpu_bytes_+=entry.gpu_bytes;
        uploaded_this_frame+=estimate;
        vehicle_gpu_.emplace(it->hash,std::move(entry));
        for(const auto key:it->texture_keys) {
            auto texture=entries_.find(key);
            if(texture!=entries_.end()) {
                free_entry(texture->second);
                entries_.erase(texture);
            }
        }
        it=vehicle_gpu_pending_.erase(it);
    }
}

bool TextureCache::set_palette(const std::uint32_t* palette_ram, PaletteFormat format) {
    if (!palette_ram)
        return false;
    std::uint32_t unpacked[1024]{};
    unpack_palette(palette_ram, format, unpacked);
    if (std::memcmp(unpacked, palette_, sizeof palette_) == 0)
        return false;
    std::memcpy(palette_, unpacked, sizeof palette_);
    // Nothing is freed (dreamcomp): indexed entries are keyed by the content of the palette banks
    // they read (bank_hash_), so the textures for the new palette are different keys and the old
    // ones stay cached for when the palette comes back. LRU eviction in begin_frame() bounds it.
    // This used to drop the whole cache with a device wait on every change.
    rehash_banks();
    return true;
}

std::size_t TextureCache::invalidate_range(std::uint32_t begin, std::uint32_t end, bool rendered) {
    if (!ctx_ || !ctx_->device() || end <= begin)
        return 0;
    // Remembered so a render target is never dumped or replaced: its content is a frame, and
    // every frame would be a new texture.
    if (rendered && replacer_.active() &&
        std::find(written_ranges_.begin(), written_ranges_.end(), std::make_pair(begin, end)) ==
            written_ranges_.end() &&
        written_ranges_.size() < 64)
        written_ranges_.emplace_back(begin, end);
    std::vector<std::uint64_t> doomed;
    for (const auto& [key, e] : entries_) {
        const std::uint32_t lo = e.info.address;
        const std::uint32_t bytes = e.info.size_bytes();
        // An entry the decoder rejected has no pixels and no size; it is kept so the failure is
        // not retried every frame, and a write cannot make it stale.
        if (bytes == 0)
            continue;
        if (lo < end && begin < lo + bytes)
            doomed.push_back(key);
    }
    if (doomed.empty())
        return 0;
    for (std::uint64_t key : doomed) {
        auto it = entries_.find(key);
        if (it == entries_.end())
            continue;
        retired_.emplace_back(frame_, std::move(it->second));
        entries_.erase(it);
    }
    overwritten += static_cast<std::uint32_t>(doomed.size());
    return doomed.size();
}

VkSampler TextureCache::sampler_for(std::uint32_t tsp, bool tiled, bool ui, bool vehicle) {
    const std::uint32_t key =
        tsp_sampler_key(tsp) | (tiled ? 0x40u : 0u) | (((tsp >> 8) & 0xFu) << 7) | (anisotropy_ << 12) | (ui ? 1u << 24 : 0u) | (vehicle ? 1u << 25 : 0u) | (stable_filter_ ? 1u << 26 : 0u);
    if (auto it = samplers_.find(key); it != samplers_.end())
        return it->second;

    // Stability is opt-in. Repeat-mapped world textures gain smooth minification;
    // native point-sampled, non-tiled menu art retains its original sampling.
    const bool bilinear = ui || vehicle || tsp_filter_mode(tsp) != 0 || (stable_filter_ && tiled);
    VkSamplerCreateInfo sci{};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = bilinear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    sci.minFilter = sci.magFilter;
    sci.anisotropyEnable = bilinear && ctx_->caps().sampler_anisotropy && anisotropy_ > 1;
    sci.maxAnisotropy = sci.anisotropyEnable
        ? std::min(static_cast<float>(anisotropy_), ctx_->caps().max_sampler_anisotropy) : 1.0f;
    // Trilinear filter modes blend between levels; the others take the nearest (dreamcomp).
    sci.mipmapMode = (tsp_filter_mode(tsp) >= 2 || (bilinear && (anisotropy_ > 1 || (stable_filter_ && !ui)))) ? VK_SAMPLER_MIPMAP_MODE_LINEAR
                                               : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    // MipMapD, as Flycast's D_Adjust_LoD_Bias table.
    static constexpr float kLodBias[16] = {0.f, -4.f, -2.f, -1.f, 0.f, 0.f, 0.f, 0.f,
                                           0.f, 0.f,  0.f,  0.f,  0.f, 0.f, 0.f, 0.f};
    sci.mipLodBias = kLodBias[(tsp >> 8) & 0xFu];
    if(stable_filter_ && !ui) sci.mipLodBias=std::max(0.f,sci.mipLodBias);
    sci.addressModeU = address_mode(tsp_clamp_u(tsp) != 0, tsp_flip_u(tsp) != 0, tiled);
    sci.addressModeV = address_mode(tsp_clamp_v(tsp) != 0, tsp_flip_v(tsp) != 0, tiled);
    if(ui) sci.addressModeU = sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    // Keep every existing UI sampler choice, including mip blending. Pinning
    // HD glyphs to level zero causes jagged text when their art is minified.
    sci.maxLod = VK_LOD_CLAMP_NONE;
    VkSampler sampler = VK_NULL_HANDLE;
    vkCreateSampler(ctx_->device(), &sci, nullptr, &sampler);
    samplers_.emplace(key, sampler);
    return sampler;
}

bool TextureCache::rendered_into(const TextureInfo& info) const {
    const std::uint32_t lo = info.address, hi = info.address + info.size_bytes();
    for (const auto& [begin, end] : written_ranges_)
        if (lo < end && begin < hi)
            return true;
    return false;
}

bool TextureCache::upload(VkCommandBuffer cmd, Entry& e, const std::vector<std::uint32_t>& pixels,
                          std::uint32_t width, std::uint32_t height,
                          const std::vector<std::vector<std::uint32_t>>* mips,
                          bool vehicle_gpu_texture) {
    // Every level goes into one staging area, base level first.
    const std::uint32_t levels = 1u + (mips ? static_cast<std::uint32_t>(mips->size()) : 0u);
    std::vector<VkDeviceSize> offsets(levels);
    VkDeviceSize bytes = 0;
    for (std::uint32_t l = 0; l < levels; ++l) {
        offsets[l] = bytes;
        const std::uint32_t lw = std::max(1u, width >> l), lh = std::max(1u, height >> l);
        bytes += (static_cast<VkDeviceSize>(lw) * lh * 4 + 15u) & ~VkDeviceSize{15};
    }
    auto level_data = [&](std::uint32_t l) -> const std::vector<std::uint32_t>& {
        return l == 0 ? pixels : (*mips)[l - 1];
    };
    VkBuffer source = VK_NULL_HANDLE;
    VkDeviceSize source_offset = 0;
    HostBuffer& ring = stage_ring_[stage_slot_];
    const VkDeviceSize at = (stage_used_ + 15u) & ~VkDeviceSize{15};
    std::uint8_t* dst = nullptr;
    if (at + bytes <= kStageBytes && ring.ensure(*ctx_, kStageBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT) &&
        ring.mapped()) {
        dst = static_cast<std::uint8_t*>(ring.mapped()) + at;
        source = ring.handle();
        source_offset = at;
        stage_used_ = at + bytes;
    } else {
        if (!e.staging.ensure(*ctx_, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT) || !e.staging.mapped())
            return false;
        dst = static_cast<std::uint8_t*>(e.staging.mapped());
        source = e.staging.handle();
    }
    for (std::uint32_t l = 0; l < levels; ++l) {
        const auto& data = level_data(l);
        std::memcpy(dst + offsets[l], data.data(), data.size() * 4);
    }

    VkImageCreateInfo ici{};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_UNORM;
    ici.extent = {width, height, 1};
    ici.mipLevels = levels;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(ctx_->device(), &ici, nullptr, &e.image) != VK_SUCCESS)
        return false;

    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(ctx_->device(), e.image, &req);
    const std::uint32_t type = find_memory_type(ctx_->physical_device(), req.memoryTypeBits,
                                                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == UINT32_MAX)
        return false;
    bool pooled = vehicle_gpu_texture && allocate_vehicle_gpu_memory(e, req);
    if (!pooled) {
        VkMemoryAllocateInfo mai{};
        mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        mai.allocationSize = req.size;
        mai.memoryTypeIndex = type;
        if (vkAllocateMemory(ctx_->device(), &mai, nullptr, &e.memory) != VK_SUCCESS)
            return false;
        e.gpu_bytes = req.size;
    }
    if (vkBindImageMemory(ctx_->device(), e.image, e.memory,
                          pooled ? e.vehicle_gpu_offset : 0) != VK_SUCCESS)
        return false;

    VkImageMemoryBarrier to_dst{};
    to_dst.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    to_dst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    to_dst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    to_dst.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    to_dst.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    to_dst.image = e.image;
    to_dst.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1};
    to_dst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                         0, nullptr, 0, nullptr, 1, &to_dst);

    std::vector<VkBufferImageCopy> copies(levels);
    for (std::uint32_t l = 0; l < levels; ++l) {
        copies[l] = VkBufferImageCopy{};
        copies[l].bufferOffset = source_offset + offsets[l];
        copies[l].imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, l, 0, 1};
        copies[l].imageExtent = {std::max(1u, width >> l), std::max(1u, height >> l), 1};
    }
    vkCmdCopyBufferToImage(cmd, source, e.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, levels,
                           copies.data());

    VkImageMemoryBarrier to_read = to_dst;
    to_read.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    to_read.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    to_read.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    to_read.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &to_read);

    VkImageViewCreateInfo vci{};
    vci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vci.image = e.image;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = VK_FORMAT_R8G8B8A8_UNORM;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, 1};
    if (vkCreateImageView(ctx_->device(), &vci, nullptr, &e.view) != VK_SUCCESS)
        return false;
    return true;
}

VkDescriptorSet TextureCache::get(VkCommandBuffer cmd, std::uint32_t tcw, std::uint32_t tsp,
                                  bool tiled) {
    if (!vram_ || !ctx_)
        return VK_NULL_HANDLE;
    // The size lives in the TSP word, the rest in the TCW; together they identify the texture, and
    // the addressing the polygons need decides the sampler bound with it.
    std::uint64_t key = (static_cast<std::uint64_t>(tcw) << 32) | (tsp & 0x3Fu) |
                        (tiled ? 0x40u : 0u) |
                        // The sampler state (filter, clamp, flip, mip D-adjust: TSP bits 8-18)
                        // is part of the descriptor set, so it is part of the key (dreamcomp):
                        // the first polygon to use a texture no longer decides it for all.
                        (static_cast<std::uint64_t>((tsp >> 8) & 0x7FFu) << 7);
    // Indexed textures: fold in the content of the palette banks they read (dreamcomp), so a
    // palette change selects a different entry instead of invalidating this one.
    {
        auto [mit, fresh] = meta_.try_emplace(key);
        Meta& meta = mit->second;
        if (fresh) {
            TextureInfo probe;
            meta.ok = describe_texture(tcw, tsp, stride_width_, probe);
            meta.indexed = meta.ok && probe.indexed();
            meta.palette_base = probe.palette_base;
            meta.palette_count = probe.format == PixelFormat::Palette4 ? 16u : 256u;
        }
        if (meta.indexed) {
            std::uint64_t h = 0x9E3779B97F4A7C15ull;
            for (std::uint32_t b = meta.palette_base / 16;
                 b < (meta.palette_base + meta.palette_count) / 16 && b < 64; ++b)
                h = (h ^ bank_hash_[b]) * 0x100000001B3ull;
            key ^= h & 0xFFFFFFFFFFFFFF80ull;  // keeps the low bits (tsp size, tiled) readable
        }
    }
    if (auto it = entries_.find(key); it != entries_.end()) {
        if (it->second.hd_deferred && hd_upgrades_this_frame_ < kHdUpgradesPerFrame) {
            // The native-resolution image kept this texture visible while HD work
            // was over budget. Retire it safely, then rebuild the entry as HD now.
            retired_.emplace_back(frame_, std::move(it->second));
            entries_.erase(it);
        } else {
            ++hits;
            it->second.last_frame = frame_;
            if(it->second.shared_vehicle_hash) {
                const auto gpu=vehicle_gpu_.find(it->second.shared_vehicle_hash);
                if(gpu!=vehicle_gpu_.end())gpu->second.last_frame=frame_;
            }
            return it->second.set;
        }
    }

    Entry e;
    e.last_frame = frame_;
    if (!describe_texture(tcw, tsp, stride_width_, e.info)) {
        ++failed;
        entries_.emplace(key, std::move(e));  // remember the failure so it is not retried per frame
        return VK_NULL_HANDLE;
    }
    // Pack and dump: the identity is a content hash, worked out only when either is on.
    std::uint64_t hash = 0;
    bool hashed = false;
    const png::Image* replacement = nullptr;
    bool hd_budget_deferred = false;
    if ((replacer_.active() || vehicles_.active()) && !rendered_into(e.info)) {
        const auto t0 = std::chrono::steady_clock::now();
        hashed = texture_hash(e.info, vram_, vram_size_, palette_, hash);
        replacer_.hash_ms +=
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0)
                .count();
        replacer_.hashed += hashed ? 1u : 0u;
    }
    bool vehicle_static_candidate = false;
    bool vehicle_paint_candidate = false;
    if (hashed && vehicles_.active() && !rendered_into(e.info)) {
        vehicle_static_candidate = vehicles_.has_static(hash);
        vehicle_paint_candidate = !vehicle_static_candidate && vehicles_.has_painted(e.info, vram_, vram_size_);
    }
    const bool pack_candidate = hashed && replacer_.replacing() && replacer_.contains(hash);
    const bool vehicle_candidate = vehicle_static_candidate || vehicle_paint_candidate;
    const bool hd_candidate = pack_candidate || vehicle_candidate;
    if (hd_candidate && hd_upgrades_this_frame_ >= kHdUpgradesPerFrame) {
        // Use the native texture for this frame; retry the HD path in later frames.
        hd_budget_deferred = true;
        e.hd_deferred = true;
    }
    if (!hd_budget_deferred && hashed && replacer_.replacing()) {
        replacement = replacer_.find(e.info, hash);
        const std::uint32_t limit = ctx_->caps().max_texture_size;
        if (replacement && limit &&
            (replacement->width > limit || replacement->height > limit)) {
            std::fprintf(stderr, "texture pack: %ux%u is larger than this GPU allows (%u)\n",
                         replacement->width, replacement->height, limit);
            replacement = nullptr;
        }
    }
    bool vehicle_replacement = false;
    bool vehicle_deferred = false;
    // Known static vehicle artwork has no per-car palette, so the HD image can
    // be used without decoding the matching low-resolution VRAM image first.
    // Painted/VQ textures still go through the native decode path below because
    // their original colours are needed to preserve each car's selected paint.
    if (!replacement && hashed && vehicles_.active() && !rendered_into(e.info) && !hd_budget_deferred) {
        const auto* static_image=vehicles_.find_static(e.info,hash,false);
        if(static_image) {
            auto gpu=vehicle_gpu_.find(hash);
            if(gpu!=vehicle_gpu_.end()) {
                replacement=static_image;
                ++vehicles_.replaced;
                gpu->second.last_frame=frame_;
            } else {
                auto pending=std::find_if(vehicle_gpu_pending_.begin(),vehicle_gpu_pending_.end(),
                    [&](const auto& candidate){return candidate.hash==hash;});
                if(pending==vehicle_gpu_pending_.end()) {
                    const auto bytes=mip_upload_bytes(static_image->width,static_image->height)+65536u;
                    if(bytes<=4u*1024u*1024u) {
                        vehicle_gpu_pending_.push_back({hash,{key},bytes});
                        vehicle_deferred=true;
                    } else {
                        replacement=static_image;
                        ++vehicles_.replaced;
                        vehicle_replacement=true;
                    }
                } else {
                    if(std::find(pending->texture_keys.begin(),pending->texture_keys.end(),key)==pending->texture_keys.end())
                        pending->texture_keys.push_back(key);
                    vehicle_deferred=true;
                }
            }
        }
        vehicle_replacement = replacement != nullptr;
        if (replacement && (replacement->width > ctx_->caps().max_texture_size ||
                            replacement->height > ctx_->caps().max_texture_size)) {
            replacement = nullptr;
            vehicle_replacement = false;
        }
    }
    const auto gpu_vehicle=vehicle_replacement?vehicle_gpu_.find(hash):vehicle_gpu_.end();
    const bool use_gpu_vehicle=gpu_vehicle!=vehicle_gpu_.end();
    std::vector<std::uint32_t> pixels;
    const auto t_decode = std::chrono::steady_clock::now();
    if (!replacement || replacer_.dumping()) {
        const bool decoded_ok = decode_texture(e.info, vram_, vram_size_, palette_, pixels);
        const auto ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                                 t_decode)
                .count());
        decode_ns += ns;
        // DREAM_TEX_SLOW=MS (dreamcomp): name every texture whose decode took longer.
        static const double slow_ms = [] {
            const char* v = std::getenv("DREAM_TEX_SLOW");
            return v && *v ? std::atof(v) : -1.0;
        }();
        if (slow_ms >= 0 && static_cast<double>(ns) * 1e-6 > slow_ms)
            std::fprintf(stderr, "texture decode %.2f ms: %s\n", static_cast<double>(ns) * 1e-6,
                         e.info.describe().c_str());
        if (!decoded_ok) {
            ++failed;
            entries_.emplace(key, std::move(e));
            return VK_NULL_HANDLE;
        }
        if (hashed)
            replacer_.dump(e.info, hash, pixels);
    }
    if(!replacement && !vehicle_deferred && vehicles_.active() && !rendered_into(e.info) && !hd_budget_deferred) {
        replacement=vehicles_.find(e.info,hash,vram_,vram_size_,pixels);
        vehicle_replacement=replacement!=nullptr;
        if(replacement && (replacement->width>ctx_->caps().max_texture_size || replacement->height>ctx_->caps().max_texture_size)) {
            replacement=nullptr;vehicle_replacement=false;
        }
    }
    if (!hd_budget_deferred && hd_candidate && (replacement || vehicle_deferred))
        ++hd_upgrades_this_frame_;
    // The rest of a mipmapped texture's chain (dreamcomp), down to 8x8: level l is the texture
    // of half the size again, which mipmap_base_offset places in the chain.
    std::vector<std::vector<std::uint32_t>> mips;
    if (!replacement && e.info.mipmapped && !std::getenv("DREAM_NO_MIPMAPS")) {
        for (std::uint32_t size = e.info.width / 2; size >= 8; size /= 2) {
            TextureInfo level = e.info;
            level.width = level.height = size;
            std::vector<std::uint32_t> px;
            if (!decode_texture(level, vram_, vram_size_, palette_, px))
                break;
            mips.push_back(std::move(px));
        }
        // DREAM_DUMP_MIPS=DIR (dreamcomp): every level of each mipmapped texture as PNGs, to
        // check the chain decodes to the same picture at each size.
        if (const char* dir = std::getenv("DREAM_DUMP_MIPS"); dir && *dir) {
            static unsigned dumped = 0;
            if (dumped < 64) {
                ++dumped;
                char name[64];
                std::snprintf(name, sizeof name, "%06x_l0_%u.png", e.info.address, e.info.width);
                png::write_file(std::filesystem::path(dir) / name, pixels.data(), e.info.width,
                                e.info.height);
                for (std::size_t l = 0; l < mips.size(); ++l) {
                    const std::uint32_t sz = e.info.width >> (l + 1);
                    std::snprintf(name, sizeof name, "%06x_l%zu_%u.png", e.info.address, l + 1, sz);
                    png::write_file(std::filesystem::path(dir) / name, mips[l].data(), sz, sz);
                }
            }
        }
    }
    const auto t_upload = std::chrono::steady_clock::now();
    const bool ui_texture = replacement && replacer_.ui_texture(hash);
    if (replacement && !use_gpu_vehicle) mips = make_mip_chain(replacement->pixels, replacement->width, replacement->height, stable_filter_ && !ui_texture);
    else if(!use_gpu_vehicle && stable_filter_ && tiled && !rendered_into(e.info) && !std::getenv("DREAM_NO_MIPMAPS")) {
        // Keep authored levels. Complete the old 8x8 tail, or generate a chain for
        // repeat-mapped world textures which never supplied native mip levels.
        const unsigned w=std::max(1u,e.info.width>>mips.size());
        const unsigned h=std::max(1u,e.info.height>>mips.size());
        auto tail=make_mip_chain(mips.empty()?pixels:mips.back(),w,h,true);
        if(!tail.empty()) {
            mips.insert(mips.end(),std::make_move_iterator(tail.begin()),std::make_move_iterator(tail.end()));
            ++generated_mip_textures;
        }
    }
    bool uploaded=false;
    if(use_gpu_vehicle) {
        e.image=gpu_vehicle->second.image;e.memory=gpu_vehicle->second.memory;
        e.view=gpu_vehicle->second.view;e.gpu_bytes=gpu_vehicle->second.gpu_bytes;
        e.owns_image=false;e.shared_vehicle_hash=hash;uploaded=true;
    } else {
        uploaded=replacement
            ? upload(cmd, e, replacement->pixels, replacement->width, replacement->height, mips.empty() ? nullptr : &mips)
            : upload(cmd, e, pixels, e.info.width, e.info.height, mips.empty() ? nullptr : &mips);
    }
    upload_ns += static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                std::chrono::steady_clock::now() - t_upload)
                                                .count());
    if (replacement && uploaded && !vehicle_replacement)
        ++replacer_.replaced;
    if (!uploaded) {
        ++failed;
        entries_.emplace(key, std::move(e));
        return VK_NULL_HANDLE;
    }
    e.sampler = sampler_for(tsp, tiled, ui_texture, vehicle_replacement);

    VkDescriptorSetAllocateInfo dsai{};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = pool_;
    dsai.descriptorSetCount = 1;
    dsai.pSetLayouts = &layout_;
    if (vkAllocateDescriptorSets(ctx_->device(), &dsai, &e.set) != VK_SUCCESS) {
        ++failed;
        error_ = "the descriptor pool is exhausted";
        entries_.emplace(key, std::move(e));
        return VK_NULL_HANDLE;
    }
    VkDescriptorImageInfo image{};
    image.sampler = e.sampler;
    image.imageView = e.view;
    image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = e.set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(ctx_->device(), 1, &write, 0, nullptr);

    ++decoded;
    VkDescriptorSet set = e.set;
    entries_.emplace(key, std::move(e));
    return set;
}

VkDescriptorSet TextureCache::fallback(VkCommandBuffer cmd) {
    if (fallback_.set)
        return fallback_.set;
    fallback_.info = TextureInfo{};
    fallback_.info.width = 1;
    fallback_.info.height = 1;
    const std::vector<std::uint32_t> white{0xFFFFFFFFu};
    if (!upload(cmd, fallback_, white, 1, 1))
        return VK_NULL_HANDLE;
    fallback_.sampler = sampler_for(0, false);
    VkDescriptorSetAllocateInfo dsai{};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = pool_;
    dsai.descriptorSetCount = 1;
    dsai.pSetLayouts = &layout_;
    if (vkAllocateDescriptorSets(ctx_->device(), &dsai, &fallback_.set) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    VkDescriptorImageInfo image{};
    image.sampler = fallback_.sampler;
    image.imageView = fallback_.view;
    image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = fallback_.set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &image;
    vkUpdateDescriptorSets(ctx_->device(), 1, &write, 0, nullptr);
    return fallback_.set;
}

void TextureCache::destroy() {
    if (!ctx_ || !ctx_->device())
        return;
    invalidate();
    for(auto& [key,entry]:vehicle_gpu_)free_entry(entry);
    vehicle_gpu_.clear();vehicle_gpu_pending_.clear();vehicle_gpu_bytes_=0;
    if (vehicle_gpu_pool_)
        vkFreeMemory(ctx_->device(), vehicle_gpu_pool_, nullptr);
    vehicle_gpu_pool_ = VK_NULL_HANDLE;
    vehicle_gpu_pool_size_ = 0;
    vehicle_gpu_pool_type_ = UINT32_MAX;
    vehicle_gpu_pool_attempted_ = false;
    vehicle_gpu_free_.clear();
    if (fallback_.view)
        vkDestroyImageView(ctx_->device(), fallback_.view, nullptr);
    if (fallback_.image)
        vkDestroyImage(ctx_->device(), fallback_.image, nullptr);
    if (fallback_.memory)
        vkFreeMemory(ctx_->device(), fallback_.memory, nullptr);
    fallback_.staging.destroy();
    for (auto& b : stage_ring_) b.destroy();
    fallback_.set = VK_NULL_HANDLE;
    fallback_.sampler = VK_NULL_HANDLE;
    for (auto& [key, sampler] : samplers_) vkDestroySampler(ctx_->device(), sampler, nullptr);
    samplers_.clear();
    if (pool_) {
        vkDestroyDescriptorPool(ctx_->device(), pool_, nullptr);
        pool_ = VK_NULL_HANDLE;
    }
    ctx_ = nullptr;
}

}  // namespace dream::render::vk

// See offscreen.h.
#include "dream/render/vk/offscreen.h"
#include <chrono>
#include <algorithm>
#include <cstdio>

namespace dream::render::vk {

Offscreen::~Offscreen() {
    destroy();
}

bool Offscreen::create(Context& ctx, std::uint32_t width, std::uint32_t height) {
    destroy();
    ctx_ = &ctx;
    extent_ = {width, height};
    if (width == 0 || height == 0) {
        error_ = "an offscreen target needs a non-empty size";
        return false;
    }

    colour_=std::make_unique<AttachmentImage>();
    // TRANSFER_SRC as well as COLOR_ATTACHMENT: the frame is copied back to the host after it is
    // drawn, and on some drivers an image without that usage cannot be a copy source at all.
    if (!colour_->create(ctx, VK_FORMAT_R8G8B8A8_UNORM, extent_,
                        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                            VK_IMAGE_USAGE_SAMPLED_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT)) {
        error_ = "could not create the offscreen colour attachment";
        return false;
    }
    const VkFormat depth_format = pick_depth_format(ctx.physical_device());
    if (!depth_.create(ctx, depth_format, extent_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                       format_has_stencil(depth_format)
                           ? VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT
                           : VK_IMAGE_ASPECT_DEPTH_BIT)) {
        error_ = "could not create the offscreen depth attachment";
        return false;
    }

    VkAttachmentDescription attachments[2]{};
    attachments[0].format = VK_FORMAT_R8G8B8A8_UNORM;
    attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    attachments[1].format = depth_format;
    attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;  // modifier volumes start clear
    attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    const VkAttachmentReference colour_ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    const VkAttachmentReference depth_ref{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colour_ref;
    subpass.pDepthStencilAttachment = &depth_ref;
    // The copy that follows the render pass reads the colour attachment, so the transfer stage has
    // to wait for the writes the subpass made.
    VkSubpassDependency after{};
    after.srcSubpass = 0;
    after.dstSubpass = VK_SUBPASS_EXTERNAL;
    after.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    after.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    after.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    after.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo rpci{};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 2;
    rpci.pAttachments = attachments;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &subpass;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &after;
    if (vkCreateRenderPass(ctx.device(), &rpci, nullptr, &render_pass_) != VK_SUCCESS) {
        error_ = "vkCreateRenderPass failed for the offscreen target";
        return false;
    }
    // A later render to a subrectangle (e.g. a rear-view mirror) keeps the main view.
    // Load/store and initial layouts do not affect render-pass compatibility.
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    if (vkCreateRenderPass(ctx.device(), &rpci, nullptr, &load_pass_) != VK_SUCCESS) {
        error_ = "vkCreateRenderPass failed for partial framebuffer rendering";
        return false;
    }

    const VkImageView views[2] = {colour_->view(), depth_.view()};
    VkFramebufferCreateInfo fbci{};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = render_pass_;
    fbci.attachmentCount = 2;
    fbci.pAttachments = views;
    fbci.width = width;
    fbci.height = height;
    fbci.layers = 1;
    if (vkCreateFramebuffer(ctx.device(), &fbci, nullptr, &framebuffer_) != VK_SUCCESS) {
        error_ = "vkCreateFramebuffer failed for the offscreen target";
        return false;
    }

    VkCommandPoolCreateInfo cpci{};
    cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpci.queueFamilyIndex = ctx.queue_family();
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    if (vkCreateCommandPool(ctx.device(), &cpci, nullptr, &pool_) != VK_SUCCESS) {
        error_ = "vkCreateCommandPool failed for the offscreen target";
        return false;
    }
    VkCommandBufferAllocateInfo cbai{};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = pool_;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    if (vkAllocateCommandBuffers(ctx.device(), &cbai, &cmd_) != VK_SUCCESS) {
        error_ = "vkAllocateCommandBuffers failed for the offscreen target";
        return false;
    }
    VkFenceCreateInfo fci{};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (vkCreateFence(ctx.device(), &fci, nullptr, &fence_) != VK_SUCCESS) {
        error_ = "vkCreateFence failed for the offscreen target";
        return false;
    }
    if (!readback_.ensure(ctx, static_cast<VkDeviceSize>(width) * height * 4,
                          VK_BUFFER_USAGE_TRANSFER_DST_BIT)) {
        error_ = "could not allocate the readback buffer";
        return false;
    }
    if (ctx.caps().timestamp_valid_bits && ctx.caps().timestamp_period>0.f) {
        VkQueryPoolCreateInfo qi{};qi.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        qi.queryType=VK_QUERY_TYPE_TIMESTAMP;qi.queryCount=2;
        if (vkCreateQueryPool(ctx.device(),&qi,nullptr,&timestamps_)!=VK_SUCCESS) timestamps_=VK_NULL_HANDLE;
    }
    return true;
}

void Offscreen::destroy() {
    if (ctx_ && ctx_->device() && pending_)
        wait();
    if (ctx_ && ctx_->device()) {
        VkDevice dev = ctx_->device();
        if (timestamps_) vkDestroyQueryPool(dev,timestamps_,nullptr);
        if (fence_)
            vkDestroyFence(dev, fence_, nullptr);
        if (pool_)
            vkDestroyCommandPool(dev, pool_, nullptr);  // frees cmd_ with it
        if (framebuffer_)
            vkDestroyFramebuffer(dev, framebuffer_, nullptr);
        for(auto& [key,t]:targets_) if(t.framebuffer) vkDestroyFramebuffer(dev,t.framebuffer,nullptr);
        targets_.clear();
        if (load_pass_)
            vkDestroyRenderPass(dev, load_pass_, nullptr);
        if (render_pass_)
            vkDestroyRenderPass(dev, render_pass_, nullptr);
    }
    fence_ = VK_NULL_HANDLE;
    timestamps_ = VK_NULL_HANDLE;
    pool_ = VK_NULL_HANDLE;
    cmd_ = VK_NULL_HANDLE;
    framebuffer_ = VK_NULL_HANDLE;
    render_pass_ = VK_NULL_HANDLE;
    load_pass_ = VK_NULL_HANDLE;
    colour_layout_ = VK_IMAGE_LAYOUT_UNDEFINED;
    readback_.destroy();
    colour_.reset();
    target_key_=0;target_rendered_=false;target_clock_=0;
    depth_.destroy();
    have_pixels_ = false;
    ctx_ = nullptr;
}

bool Offscreen::has_target(std::uint32_t address) const noexcept {
    if(address==target_key_) return target_rendered_;
    auto it=targets_.find(address);return it!=targets_.end() && it->second.rendered;
}

bool Offscreen::select_target(std::uint32_t address) {
    if(!ctx_ || !colour_) return false;
    if(address==target_key_) return true;
    if(!target_rendered_ && targets_.empty()) {target_key_=address;return true;}
    auto node=targets_.extract(address);
    ColourTarget incoming;
    if(!node.empty()) incoming=std::move(node.mapped());
    else {
        incoming.image=std::make_unique<AttachmentImage>();
        if(!incoming.image->create(*ctx_,VK_FORMAT_R8G8B8A8_UNORM,extent_,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT)) {error_="could not allocate guest framebuffer colour target";return false;}
        const VkImageView views[2]={incoming.image->view(),depth_.view()};
        VkFramebufferCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        ci.renderPass=render_pass_;ci.attachmentCount=2;ci.pAttachments=views;
        ci.width=extent_.width;ci.height=extent_.height;ci.layers=1;
        if(vkCreateFramebuffer(ctx_->device(),&ci,nullptr,&incoming.framebuffer)!=VK_SUCCESS) {
            error_="could not create guest framebuffer target";return false;
        }
    }
    std::swap(colour_,incoming.image);std::swap(framebuffer_,incoming.framebuffer);
    std::swap(colour_layout_,incoming.layout);std::swap(target_rendered_,incoming.rendered);
    incoming.used=++target_clock_;targets_[target_key_]=std::move(incoming);target_key_=address;
    have_pixels_=false;host_frame_=false;
    // Active plus two retained colour images: guest double/triple buffering, one shared depth image.
    if(targets_.size()>2) {
        auto oldest=std::min_element(targets_.begin(),targets_.end(),
            [](const auto& a,const auto& b){return a.second.used<b.second.used;});
        vkQueueWaitIdle(ctx_->queue()); // eviction may retire an image the presenter was sampling
        vkDestroyFramebuffer(ctx_->device(),oldest->second.framebuffer,nullptr);
        targets_.erase(oldest);
    }
    return true;
}

bool Offscreen::render(Renderer& renderer, const Frame& frame, const FrameGeometry& geometry) {
    if (!ctx_ || !cmd_)
        return false;
    // The previous frame must be finished before its command buffer (and the renderer's per-frame
    // buffers, rewritten in prepare) are reused.
    if (!wait())
        return false;
    const auto cpu_start=std::chrono::steady_clock::now();
    vkResetCommandBuffer(cmd_, 0);
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkBeginCommandBuffer(cmd_, &bi) != VK_SUCCESS) {
        error_ = "vkBeginCommandBuffer failed";
        return false;
    }

    if(timestamps_) {
        vkCmdResetQueryPool(cmd_,timestamps_,0,2);
        vkCmdWriteTimestamp(cmd_,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,timestamps_,0);
    }
    renderer.prepare(cmd_, frame);  // texture uploads happen outside the render pass

    // The presenter may still be sampling the previous frame from this image in a command buffer
    // submitted earlier on the same queue: wait for those reads before drawing over it.
    vkCmdPipelineBarrier(cmd_, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0, nullptr, 0,
                         nullptr);

    const bool preserve = geometry.preserve_colour && colour_layout_ != VK_IMAGE_LAYOUT_UNDEFINED;
    if (preserve) {
        VkImageMemoryBarrier b{};
        b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.srcAccessMask=VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        b.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        b.oldLayout=colour_layout_; b.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.image=colour_->image(); b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        vkCmdPipelineBarrier(cmd_,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,0,nullptr,0,nullptr,1,&b);
    }

    VkClearValue clears[2]{};
    clears[0].color = {{0.0f, 0.0f, 0.0f, 1.0f}};
    clears[1].depthStencil = {0.0f, 0};  // the hardware's depth grows towards the viewer
    VkRenderPassBeginInfo rpbi{};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = preserve ? load_pass_ : render_pass_;
    rpbi.framebuffer = framebuffer_;
    rpbi.renderArea.extent = extent_;
    rpbi.clearValueCount = 2;
    rpbi.pClearValues = clears;
    vkCmdBeginRenderPass(cmd_, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    const VkViewport viewport{
        0.0f, 0.0f, static_cast<float>(extent_.width), static_cast<float>(extent_.height),
        0.0f, 1.0f};
    const auto clip = geometry.clip_enabled
        ? scale_clip(geometry.clip,geometry.left,geometry.top,geometry.width,geometry.height,extent_.width,extent_.height)
        : ClipRect{0,0,extent_.width,extent_.height};
    const VkRect2D scissor{{static_cast<std::int32_t>(clip.x),static_cast<std::int32_t>(clip.y)},
                          {clip.width,clip.height}};
    if (preserve && geometry.clear_colour && clip.width && clip.height) {
        VkClearAttachment clear{};
        clear.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;
        clear.colorAttachment=0; clear.clearValue=clears[0];
        VkClearRect rect{scissor,0,1};
        vkCmdClearAttachments(cmd_,1,&clear,1,&rect);
    }
    vkCmdSetViewport(cmd_, 0, 1, &viewport);
    vkCmdSetScissor(cmd_, 0, 1, &scissor);
    renderer.draw(cmd_, frame, geometry, extent_);
    vkCmdEndRenderPass(cmd_);

    // The render pass left the colour image as a transfer source, so the copy needs no barrier of
    // its own; the subpass dependency above orders it.
    if (readback) {
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {extent_.width, extent_.height, 1};
        vkCmdCopyImageToBuffer(cmd_, colour_->image(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               readback_.handle(), 1, &copy);
    } else {
        // Direct present: hand the image to the fragment shader instead of copying it out.
        VkImageMemoryBarrier b{};
        b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;  // the render pass's final layout
        b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = colour_->image();
        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdPipelineBarrier(cmd_, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    }
    if(timestamps_) vkCmdWriteTimestamp(cmd_,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,timestamps_,1);
    if (vkEndCommandBuffer(cmd_) != VK_SUCCESS) {
        error_ = "vkEndCommandBuffer failed";
        return false;
    }

    vkResetFences(ctx_->device(), 1, &fence_);
    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd_;
    if (vkQueueSubmit(ctx_->queue(), 1, &si, fence_) != VK_SUCCESS) {
        error_ = "vkQueueSubmit failed";
        return false;
    }
    pending_ = true;
    target_rendered_ = true;
    colour_layout_ = readback ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    // With readback on, callers read pixels() straight after: it waits there.
    have_pixels_ = false;
    host_frame_ = readback;
    ++frames;
    if(cpu_ms_.size()<65536) cpu_ms_.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-cpu_start).count());
    return true;
}

bool Offscreen::wait() {
    if (!pending_)
        return true;
    pending_ = false;
    // One second is far longer than any frame takes; waiting for ever would turn a lost device
    // into a hung launcher with nothing on screen to say so.
    if (vkWaitForFences(ctx_->device(), 1, &fence_, VK_TRUE, 1'000'000'000ull) != VK_SUCCESS) {
        error_ = "the GPU did not finish the frame within a second";
        return false;
    }
    if(timestamps_) {
        std::uint64_t t[2]{};
        if(vkGetQueryPoolResults(ctx_->device(),timestamps_,0,2,sizeof(t),t,sizeof(t[0]),VK_QUERY_RESULT_64_BIT)==VK_SUCCESS) {
            const auto bits=ctx_->caps().timestamp_valid_bits;
            const std::uint64_t mask=bits>=64?~std::uint64_t{0}:((std::uint64_t{1}<<bits)-1);
            if(gpu_ms_.size()<65536)gpu_ms_.push_back(static_cast<double>((t[1]-t[0])&mask)*ctx_->caps().timestamp_period*1e-6);
        }
    }
    return true;
}

void Offscreen::report_timing() {
    wait();
    auto report=[](std::vector<double> v,const char* name) {
        if(v.empty()) { std::printf("metrics: %s unavailable\n",name);return; }
        std::sort(v.begin(),v.end());double sum=0;for(auto n:v)sum+=n;
        auto p=[&](double q){return v[static_cast<std::size_t>(q*(v.size()-1))];};
        std::printf("metrics: %s samples %zu mean %.3f p50 %.3f p95 %.3f p99 %.3f max %.3f ms\n",name,v.size(),sum/v.size(),p(.5),p(.95),p(.99),v.back());
    };
    report(cpu_ms_,"CPU render recording");report(gpu_ms_,"GPU render+uploads");
}

bool Offscreen::copy_to_host() {
    if (!ctx_ || !cmd_ || !target_rendered_ || !wait())
        return false;
    vkResetCommandBuffer(cmd_, 0);
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkBeginCommandBuffer(cmd_, &bi) != VK_SUCCESS)
        return false;
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    const bool shader_read = colour_layout_ == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    b.srcAccessMask = shader_read ? VK_ACCESS_SHADER_READ_BIT : VK_ACCESS_TRANSFER_READ_BIT;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    b.oldLayout = colour_layout_;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = colour_->image();
    b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(cmd_, shader_read ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &b);
    VkBufferImageCopy copy{};
    copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.imageExtent = {extent_.width, extent_.height, 1};
    vkCmdCopyImageToBuffer(cmd_, colour_->image(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                           readback_.handle(), 1, &copy);
    std::swap(b.oldLayout, b.newLayout);
    b.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    b.dstAccessMask = shader_read ? VK_ACCESS_SHADER_READ_BIT : VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd_, VK_PIPELINE_STAGE_TRANSFER_BIT, shader_read ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &b);
    if (vkEndCommandBuffer(cmd_) != VK_SUCCESS)
        return false;
    vkResetFences(ctx_->device(), 1, &fence_);
    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd_;
    if (vkQueueSubmit(ctx_->queue(), 1, &si, fence_) != VK_SUCCESS)
        return false;
    // The final barrier restores the selected target's original layout.
    return vkWaitForFences(ctx_->device(), 1, &fence_, VK_TRUE, 1'000'000'000ull) == VK_SUCCESS;
}

void Offscreen::copy_preview(VkCommandBuffer cmd, AttachmentImage& destination, VkExtent2D size) {
    VkImageMemoryBarrier barriers[2]{};
    for(auto& b:barriers) {
        b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    }
    barriers[0].image=colour_->image();
    barriers[0].oldLayout=colour_layout_;
    barriers[0].newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barriers[0].srcAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT;
    barriers[0].dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    barriers[1].image=destination.image();
    barriers[1].oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    barriers[1].newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barriers[1].dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
        0,0,nullptr,0,nullptr,2,barriers);
    VkImageBlit blit{};
    blit.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    blit.dstSubresource=blit.srcSubresource;
    blit.srcOffsets[1]={int(extent_.width),int(extent_.height),1};
    blit.dstOffsets[1]={int(size.width),int(size.height),1};
    vkCmdBlitImage(cmd,colour_->image(),VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        destination.image(),VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_LINEAR);
    barriers[0].oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barriers[0].newLayout=colour_layout_;
    barriers[0].srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    barriers[0].dstAccessMask=VK_ACCESS_MEMORY_READ_BIT;
    barriers[1].oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barriers[1].newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barriers[1].srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    barriers[1].dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
        0,0,nullptr,0,nullptr,2,barriers);
}

const std::uint32_t* Offscreen::pixels() noexcept {
    if(!target_rendered_) return nullptr;
    if (!have_pixels_ && host_frame_ && wait())
        have_pixels_ = true;  // the render itself copied it; it only had to finish
    if (!have_pixels_ && !host_frame_ && copy_to_host())
        have_pixels_ = true;
    if (!have_pixels_)
        return nullptr;
    return static_cast<const std::uint32_t*>(readback_.mapped());
}

}  // namespace dream::render::vk

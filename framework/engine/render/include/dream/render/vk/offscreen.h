// Rendering a frame at the guest's own resolution (WP2.3 step 6).
//
// The renderer draws into an image of its own rather than straight into the window. Two reasons,
// and both matter more than the extra copy costs:
//
//   * The guest expects the frame to end up in video memory, at the address FB_W_SOF1 names. A
//     title that renders geometry and then writes pixels over it, or samples what it just drew as
//     a texture, only works when the rendered frame is really there. That needs the pixels back on
//     the host, which needs somewhere to read them from.
//   * Render size and window size stop being the same number. Drawing at two or four times the
//     guest's resolution is then a change to one argument rather than a change to the design.
//
// The readback is synchronous: record, submit, wait. A frame is a megabyte or so and the guest is
// blocked on the render anyway, which is exactly what the hardware makes it do.
#pragma once

#include <cstdint>
#include <string>
#include <memory>
#include <unordered_map>

#include "dream/render/vk/context.h"
#include "dream/render/vk/renderer.h"
#include "dream/render/vk/resources.h"

#include <vulkan/vulkan.h>

namespace dream::render::vk {

class Offscreen {
public:
    Offscreen() = default;
    ~Offscreen();
    Offscreen(const Offscreen&) = delete;
    Offscreen& operator=(const Offscreen&) = delete;

    // Colour and depth attachments at `width` by `height`, a render pass that leaves the colour
    // image ready to copy, and the command buffer and fence used to submit one frame.
    bool create(Context& ctx, std::uint32_t width, std::uint32_t height);
    void destroy();

    // The render pass the renderer's pipelines are built against. Valid after create().
    VkRenderPass render_pass() const noexcept { return render_pass_; }
    VkExtent2D extent() const noexcept { return extent_; }
    std::uint32_t width() const noexcept { return extent_.width; }
    std::uint32_t height() const noexcept { return extent_.height; }

    // Draws one decoded frame and waits for it to finish. Afterwards pixels() holds the result.
    bool render(Renderer& renderer, const Frame& frame, const FrameGeometry& geometry);

    // The last rendered frame as RGBA8888, width() * height() pixels, row 0 at the top. Null
    // before the first successful render().
    // The rendered frame on the host. With `readback` off (dreamcomp's direct present) the copy
    // is made here, on the first call after a render, so anything that needs the pixels --
    // screenshots, F11, overlays, framebuffer write-back -- still gets them, and a frame nobody
    // asks for never leaves the GPU.
    const std::uint32_t* pixels() noexcept;
    // false: render() leaves the colour image ready to sample (sampled_view()) and skips the copy.
    bool readback = true;
    // Queue a GPU-only scaled copy on the presentation command buffer.
    void copy_preview(VkCommandBuffer cmd, AttachmentImage& destination, VkExtent2D size);
    VkImageView sampled_view() const noexcept { return colour_ ? colour_->view() : VK_NULL_HANDLE; }
    bool has_frame() const noexcept { return target_rendered_; }
    bool has_target(std::uint32_t address) const noexcept;
    bool select_target(std::uint32_t address);

    const std::string& error() const noexcept { return error_; }
    std::uint64_t frames = 0;
    void report_timing();

private:
    Context* ctx_ = nullptr;
    VkExtent2D extent_{};
    std::unique_ptr<AttachmentImage> colour_;
    AttachmentImage depth_;
    struct ColourTarget {
        std::unique_ptr<AttachmentImage> image;
        VkFramebuffer framebuffer = VK_NULL_HANDLE;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        bool rendered = false;
        std::uint64_t used = 0;
    };
    std::unordered_map<std::uint32_t,ColourTarget> targets_;
    std::uint32_t target_key_ = 0;
    bool target_rendered_ = false;
    std::uint64_t target_clock_ = 0;
    VkRenderPass render_pass_ = VK_NULL_HANDLE;
    VkRenderPass load_pass_ = VK_NULL_HANDLE;
    VkImageLayout colour_layout_ = VK_IMAGE_LAYOUT_UNDEFINED;
    VkFramebuffer framebuffer_ = VK_NULL_HANDLE;
    VkCommandPool pool_ = VK_NULL_HANDLE;
    VkCommandBuffer cmd_ = VK_NULL_HANDLE;
    VkFence fence_ = VK_NULL_HANDLE;
    VkQueryPool timestamps_ = VK_NULL_HANDLE;
    std::vector<double> gpu_ms_, cpu_ms_;
    HostBuffer readback_;
    bool have_pixels_ = false;
    bool copy_to_host();
    // Pipelining (dreamcomp): render() returns once the frame is submitted; the CPU waits for it
    // only when it next needs the command buffer or the pixels.
    bool pending_ = false;
    bool host_frame_ = false;  // the last render already copied the frame to the host
public:
    // Blocks until the last submitted render has finished on the GPU. False on a device timeout.
    bool wait();
    std::string error_;
};

}  // namespace dream::render::vk

#version 450
// The guest's own framebuffer, decoded to RGBA and uploaded. Whatever put the pixels there, a
// render or a direct write by the title, they arrive here the same way.
//
// When the image is larger than the area it is drawn into -- which is every run with --scale above
// 1 -- each output pixel covers several source pixels, and this averages all of them. Picking one
// and discarding the rest is what a plain nearest-neighbour sampler does, and it throws away the
// entire point of drawing at a higher resolution: supersampling only becomes anti-aliasing at the
// moment the extra samples are averaged. Sparse sampling of a detailed image is also what makes
// fine detail crawl and sparkle while the camera moves.
//
// Magnification is left alone: `taps` falls to 1 and the sampler's own filter decides, so the
// guest's pixels are still shown as pixels unless Presenter::smooth asks otherwise.
layout(set = 0, binding = 0) uniform sampler2D image;

layout(push_constant) uniform Push {
    vec2 scale;
    vec2 offset;
    vec2 texel;  // one source texel in texture coordinates
    vec2 taps;   // source texels covered per output pixel, per axis; 1 when magnifying
    vec2 mode;   // x: 1 keeps the texture's (premultiplied) alpha -- an overlay layer (dreamcomp)
    vec2 quality; // edge AA enabled; sharpening strength
} push;

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 colour;

// Four per axis is sixteen samples, which covers --scale 4 into any window big enough to be worth
// looking at. Beyond that the extra taps buy less than they cost.
const int kMaxTaps = 4;

float luma(vec3 c) { return dot(c,vec3(0.299,0.587,0.114)); }

vec3 resolved_rgb(vec2 uv) {
    // Post effects must see the same resolved footprint as the centre pixel.
    // Sampling raw high-resolution texels here would undo SSAA at glyph/mesh edges.
    ivec2 n=ivec2(clamp(ceil(push.taps-0.05),vec2(1),vec2(float(kMaxTaps))));
    if(n.x==1 && n.y==1)return texture(image,uv).rgb;
    vec2 first=uv-0.5*(vec2(n)-1.0)*push.texel;
    vec3 sum=vec3(0);
    for(int y=0;y<n.y;++y)for(int x=0;x<n.x;++x)
        sum+=texture(image,first+vec2(float(x),float(y))*push.texel).rgb;
    return sum/float(n.x*n.y);
}

vec3 edge_aa(vec2 uv,vec2 pixel,vec3 center) {
    vec3 nw=resolved_rgb(uv+pixel*vec2(-1,-1));
    vec3 ne=resolved_rgb(uv+pixel*vec2(1,-1));
    vec3 sw=resolved_rgb(uv+pixel*vec2(-1,1));
    vec3 se=resolved_rgb(uv+pixel*vec2(1,1));
    float c=luma(center),a=luma(nw),b=luma(ne),d=luma(sw),e=luma(se);
    float lo=min(c,min(min(a,b),min(d,e))),hi=max(c,max(max(a,b),max(d,e)));
    if(hi-lo<max(0.04,hi*0.125))return center;
    // Follow the local diagonal rather than blurring every pixel uniformly.
    vec2 dir=vec2(-((a+b)-(d+e)),(a+d)-(b+e));
    float reduction=max((a+b+d+e)*0.03125,0.0078125);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduction),vec2(-8),vec2(8))*pixel;
    vec3 narrow=0.5*(resolved_rgb(uv-dir/6.0)+resolved_rgb(uv+dir/6.0));
    vec3 wide=0.5*narrow+0.25*(resolved_rgb(uv-dir*0.5)+resolved_rgb(uv+dir*0.5));
    float v=luma(wide);
    return v<lo || v>hi?narrow:wide;
}

vec4 finish_image(vec4 source) {
    // The full-resolution premultiplied HUD layer must keep its exact RGB/alpha.
    if(push.mode.x>0.5)return source;
    vec3 c=source.rgb;
    vec2 pixel=push.texel*max(push.taps,vec2(1.0));
    // Downsampling already resolves edges. Preserve that resolve, including the
    // fractional footprints used by windowed HD menus.
    if(push.quality.x>0.5 && max(push.taps.x,push.taps.y)<1.05)c=edge_aa(v_uv,pixel,c);
    if(push.quality.y>0.0) {
        vec3 n=resolved_rgb(v_uv-vec2(0,pixel.y));
        vec3 s=resolved_rgb(v_uv+vec2(0,pixel.y));
        vec3 w=resolved_rgb(v_uv-vec2(pixel.x,0));
        vec3 e=resolved_rgb(v_uv+vec2(pixel.x,0));
        vec3 lo=min(c,min(min(n,s),min(w,e))),hi=max(c,max(max(n,s),max(w,e)));
        float contrast=luma(hi)-luma(lo);
        // Reduce sharpening at high-contrast edges; clamp to the neighbourhood
        // to avoid bright/dark ringing and amplification of subpixel detail.
        float strength=push.quality.y*(1.0-smoothstep(0.15,0.6,contrast));
        c=clamp(c+(c-0.25*(n+s+w+e))*strength,lo,hi);
    }
    return vec4(c,1.0);
}

void main() {
    // The covering triangle reaches past the image once it is letterboxed or pillarboxed: nothing
    // outside the image is drawn, so the bars keep the clear colour (dreamcomp; this used to smear
    // the image's last row and column across them).
    if (any(lessThan(v_uv, vec2(0.0))) || any(greaterThan(v_uv, vec2(1.0))))
        discard;
    // Rounded up, not truncated. A footprint of 2.67 texels wants three taps; taking two leaves a
    // third of it unsampled, which is the aliasing this exists to remove. The small bias keeps a
    // 1:1 image on the single-tap path, where any averaging would only blur it -- without it a
    // footprint of 1.33, which is what --scale 2 produces in a 960x720 window, would round down to
    // one tap and get nothing.
    const ivec2 n = ivec2(clamp(ceil(push.taps - 0.05), vec2(1.0), vec2(float(kMaxTaps))));
    if (n.x == 1 && n.y == 1) {
        const vec4 t = texture(image, v_uv);
        colour = finish_image(t);
        return;
    }
    // Taps are spread one source texel apart and centred on the output pixel, so the footprint is
    // the region that pixel actually covers rather than something offset to one side of it.
    const vec2 first = v_uv - 0.5 * (vec2(n) - 1.0) * push.texel;
    vec4 sum = vec4(0.0);
    for (int y = 0; y < n.y; ++y)
        for (int x = 0; x < n.x; ++x)
            sum += texture(image, first + vec2(float(x), float(y)) * push.texel);
    sum /= float(n.x * n.y);
    colour = finish_image(sum);
}

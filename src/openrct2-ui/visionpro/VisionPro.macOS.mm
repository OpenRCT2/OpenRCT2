/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

// The headset's renderer (VisionPro.h). The drawing engines hand each finished frame over as palette indices
// (SubmitFrame); a thread of its own draws the newest frame at the headset's rate, whatever rate the game runs at.
//
// The headset sees the game's frame on a screen floating in the room: the frame, coloured through its palette and
// its LightFX light, and the pointer just in front of it.

#if defined(__APPLE__) && defined(ENABLE_VISIONPRO)

    #include "VisionPro.h"

    #include "VisionProBridge.h"

    #import <AppKit/AppKit.h>
    #import <Metal/Metal.h>
    #include <atomic>
    #include <mutex>
    #include <openrct2/Context.h>
    #include <openrct2/Diagnostic.h>
    #include <openrct2/Input.h>
    #include <openrct2/drawing/LightFX.h>
    #include <os/log.h>
    #include <pthread.h>
    #include <simd/simd.h>

using namespace OpenRCT2;

// VisionPro.swift (main thread): adds Window › Show on Apple Vision Pro; closes the space, then calls
// openrct2_visionpro_space_closed
extern "C" void openrct2_visionpro_install_menu(void);
extern "C" void openrct2_visionpro_close_space(void);

namespace
{
    // In metres, placed for the player's first pose of each session: ahead of the head and a little above it
    constexpr float kScreenWidth = 2.0f;
    constexpr float kScreenDistance = 2.5f;
    constexpr float kScreenRise = 0.1f;
    // How far the pointer floats in front of the surface, in metres
    constexpr float kPointerLift = 0.004f;

    // The pointer: an arrow, '#' outline and '.' fill, drawn kPointerTexels texels a pixel so it stays sharp
    constexpr const char* kArrow[] = {
        "#           ", "##          ", "#.#         ", "#..#        ", "#...#       ", "#....#      ",
        "#.....#     ", "#......#    ", "#.......#   ", "#........#  ", "#.....##### ", "#..#..#     ",
        "#.# #..#    ", "##  #..#    ", "#    #..#   ", "     #..#   ", "      ##    ",
    };
    constexpr uint32_t kArrowRows = sizeof(kArrow) / sizeof(kArrow[0]);
    constexpr uint32_t kArrowColumns = 12;
    constexpr uint32_t kPointerTexels = 4;

    // ---------- Frames from the game ----------

    // The game writes a slot no one reads and publishes it as the newest; the headset reads the newest.
    // Four slots: one newest, up to three still read by frames in flight.
    constexpr int kSlotCount = 4;

    struct FrameSlot
    {
        id<MTLTexture> indices; // R8Uint
        id<MTLTexture> lights;  // R8Unorm: LightFX's light
        bool hasLights = false;
        Drawing::GamePalette palette{};
        Drawing::GamePalette lightPalette{};
        simd_float2 pointer = { 0, 0 }; // frame pixels
        bool pointerShown = false;
        uint64_t sequence = 0;
        int readers = 0;
    };

    std::mutex gFramesMutex;
    FrameSlot gSlots[kSlotCount];
    int gNewestSlot = -1;
    uint64_t gSequence = 0;

    id<MTLDevice> gDevice; // the headset layer's, set before gDrawing
    std::atomic<bool> gDrawing{ false };
    std::atomic<bool> gRenderThreadRunning{ false }; // until the thread has let go of the layer
    std::atomic<bool> gSpaceClosed{ false };

    bool IsActive()
    {
        return gDrawing.load(std::memory_order_acquire);
    }

    // ---------- The headset ----------

    NSString* const kShaderSource = @R"(
#include <metal_stdlib>
using namespace metal;

// Palette indices to colour
struct FullscreenOut { float4 position [[position]]; };

vertex FullscreenOut fullscreen_vertex(uint vid [[vertex_id]]) {
    float2 p = float2((vid << 1) & 2, vid & 2);
    return { float4(p * 2 - 1, 0, 1) };
}

float3 linear_colour(float3 c) {
    return select(pow((c + 0.055) / 1.055, 2.4), c / 12.92, c <= 0.04045);
}

// A palette index's colour, lit as the Mac's frame lights it (LightFx::RenderToTexture): its light colour added in
// proportion to the pixel's light (0...255), in sRGB
float3 lit_colour(uint index, float light, constant uchar4* palette, constant uchar4* lightPalette) {
    float3 c = float3(palette[index].zyx) / 255.0;
    if (light > 0) c = min(c + float3(lightPalette[index].zyx) / 255.0 * (light * 6.0 / 256.0), 1.0);
    return linear_colour(c);
}

// The flat layer: the frame
struct FlatLayers { uint lit; };

fragment float4 flat_fragment(FullscreenOut in [[stage_in]], texture2d<uint> indices [[texture(0)]],
                              texture2d<float> lights [[texture(1)]], constant uchar4* palette [[buffer(0)]],
                              constant uchar4* lightPalette [[buffer(1)]], constant FlatLayers& layers [[buffer(2)]]) {
    uint2 p = uint2(in.position.xy);
    uint index = indices.read(p).r;
    float light = layers.lit != 0 ? round(lights.read(p).r * 255) : 0;
    return float4(lit_colour(index, light, palette, lightPalette), 1);
}

// A flat, premultiplied layer over a rectangle of the frame: the frame, or the pointer
struct OverlayUniforms {
    float4x4 modelViewProjection;
    float4 rect; // in the frame's uv
    float z;
    uint layer;
};
struct OverlayOut { float4 position [[position]]; float2 uv; uint layer [[render_target_array_index]]; };

vertex OverlayOut overlay_vertex(uint vid [[vertex_id]], constant OverlayUniforms& u [[buffer(0)]]) {
    float2 corner = float2(vid & 1, vid >> 1);
    float2 at = mix(u.rect.xy, u.rect.zw, corner);
    return { u.modelViewProjection * float4(at.x - 0.5, 0.5 - at.y, u.z, 1), corner, u.layer };
}

fragment float4 overlay_fragment(OverlayOut in [[stage_in]], texture2d<float> colour [[texture(0)]],
                                 sampler s [[sampler(0)]]) {
    float4 c = colour.sample(s, in.uv);
    if (c.a < 0.25) discard_fragment(); // its depth only where it mostly covers
    return c;
}
)";

    struct FlatLayers
    {
        uint32_t lit;
    };

    struct OverlayUniforms
    {
        simd_float4x4 modelViewProjection;
        simd_float4 rect;
        float z;
        uint32_t layer;
    };

    enum class Blending
    {
        none,
        premultiplied,
    };

    // Where the head's pose puts things: its position and its heading across the floor
    struct Heading
    {
        simd_float3 position, forward, right;
    };

    Heading HeadingOf(simd_float4x4 head)
    {
        simd_float3 forward = -head.columns[2].xyz;
        forward.y = 0;
        forward = simd_length(forward) > 1e-3f ? simd_normalize(forward) : simd_make_float3(0, 0, -1);
        return { head.columns[3].xyz, forward, simd_cross(forward, simd_make_float3(0, 1, 0)) };
    }

    bool gSceneAdded = false; // main thread

    // Also to the unified log (subsystem io.openrct2.visionpro), next to the system's RemoteCompositor messages
    os_log_t VisionProLog()
    {
        static os_log_t log = os_log_create("io.openrct2.visionpro", "renderer");
        return log;
    }

    void LogInfo(NSString* message)
    {
        LOG_INFO("[Vision Pro] %s", message.UTF8String);
        os_log(VisionProLog(), "%{public}s", message.UTF8String);
    }

    void LogError(NSString* message)
    {
        LOG_ERROR("[Vision Pro] %s", message.UTF8String);
        os_log_error(VisionProLog(), "%{public}s", message.UTF8String);
    }

    class API_AVAILABLE(macos(26.0)) Renderer
    {
        id<MTLDevice> _device;
        id<MTLCommandQueue> _queue;
        id<MTLLibrary> _library;
        id<MTLRenderPipelineState> _flatPipeline;
        NSMutableDictionary<NSString*, id<MTLRenderPipelineState>>* _layerPipelines = [NSMutableDictionary dictionary];
        id<MTLDepthStencilState> _alwaysState; // drawn in order, depth written
        id<MTLSamplerState> _sampler;
        id<MTLTexture> _pointerTexture;
        id<MTLTexture> _noLights; // 1×1, for frames without

        // The newest frame: its flat layer in colour, and the pointer
        id<MTLTexture> _flat;
        simd_float2 _pointer = { 0, 0 };
        bool _pointerShown = false;
        uint64_t _shownSequence = 0;
        Drawing::GamePalette _lightPalette{};
        id<MTLTexture> _lights; // the newest frame's light, or _noLights

        bool _placed = false;
        simd_float4x4 _placedFor; // the head's pose the screen was placed for

        id<MTLRenderPipelineState> MakePipeline(NSString* vertex, NSString* fragment, MTLPixelFormat colour,
                                                MTLPixelFormat depth, Blending blending = Blending::none)
        {
            MTLRenderPipelineDescriptor* descriptor = [MTLRenderPipelineDescriptor new];
            descriptor.vertexFunction = [_library newFunctionWithName:vertex];
            descriptor.fragmentFunction = [_library newFunctionWithName:fragment];
            MTLRenderPipelineColorAttachmentDescriptor* attachment = descriptor.colorAttachments[0];
            attachment.pixelFormat = colour;
            switch (blending)
            {
                case Blending::none:
                    break;
                case Blending::premultiplied:
                    attachment.blendingEnabled = YES;
                    attachment.sourceRGBBlendFactor = MTLBlendFactorOne;
                    attachment.sourceAlphaBlendFactor = MTLBlendFactorOne;
                    attachment.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
                    attachment.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
                    break;
            }
            descriptor.depthAttachmentPixelFormat = depth;
            descriptor.inputPrimitiveTopology = MTLPrimitiveTopologyClassTriangle;
            NSError* error = nil;
            id<MTLRenderPipelineState> pipeline = [_device newRenderPipelineStateWithDescriptor:descriptor error:&error];
            if (pipeline == nil)
                LogError([NSString stringWithFormat:@"No %@ pipeline: %@", fragment, error.localizedDescription]);
            return pipeline;
        }

    public:
        bool Setup(id<MTLDevice> device)
        {
            _device = device;
            NSError* error = nil;
            MTLCompileOptions* options = [MTLCompileOptions new];
            _library = [device newLibraryWithSource:kShaderSource options:options error:&error];
            if (_library == nil)
            {
                LogError([NSString stringWithFormat:@"No shader library: %@", error.localizedDescription]);
                return false;
            }

            _flatPipeline = MakePipeline(@"fullscreen_vertex", @"flat_fragment", MTLPixelFormatRGBA8Unorm_sRGB,
                                         MTLPixelFormatInvalid);

            MTLDepthStencilDescriptor* depth = [MTLDepthStencilDescriptor new];
            depth.depthCompareFunction = MTLCompareFunctionAlways;
            depth.depthWriteEnabled = YES;
            _alwaysState = [device newDepthStencilStateWithDescriptor:depth];

            MTLSamplerDescriptor* sampler = [MTLSamplerDescriptor new];
            sampler.minFilter = MTLSamplerMinMagFilterLinear;
            sampler.magFilter = MTLSamplerMinMagFilterLinear;
            sampler.mipFilter = MTLSamplerMipFilterLinear;
            sampler.maxAnisotropy = 8;
            sampler.sAddressMode = MTLSamplerAddressModeClampToEdge;
            sampler.tAddressMode = MTLSamplerAddressModeClampToEdge;
            _sampler = [device newSamplerStateWithDescriptor:sampler];

            _queue = [device newCommandQueue];
            _pointerTexture = MakePointerTexture();
            _noLights = MakeBlank(MTLPixelFormatR8Unorm);
            _lights = _noLights;
            return _flatPipeline != nil && _alwaysState != nil && _sampler != nil && _queue != nil
                && _pointerTexture != nil && _noLights != nil;
        }

        // A 1×1 texture of 0
        id<MTLTexture> MakeBlank(MTLPixelFormat format)
        {
            MTLTextureDescriptor* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                                                  width:1
                                                                                                 height:1
                                                                                              mipmapped:NO];
            descriptor.usage = MTLTextureUsageShaderRead;
            descriptor.storageMode = MTLStorageModeShared;
            id<MTLTexture> texture = [_device newTextureWithDescriptor:descriptor];
            const uint8_t zero = 0;
            [texture replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:&zero bytesPerRow:1];
            return texture;
        }

        // The arrow, premultiplied, kPointerTexels texels a pixel and mipmapped
        id<MTLTexture> MakePointerTexture()
        {
            constexpr uint32_t width = kArrowColumns * kPointerTexels, height = kArrowRows * kPointerTexels;
            std::vector<uint32_t> texels(width * height, 0);
            for (uint32_t y = 0; y < height; y++)
            {
                for (uint32_t x = 0; x < width; x++)
                {
                    const char c = kArrow[y / kPointerTexels][x / kPointerTexels];
                    texels[y * width + x] = c == '#' ? 0xFF000000u : c == '.' ? 0xFFFFFFFFu : 0; // RGBA, little endian
                }
            }
            MTLTextureDescriptor* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm_sRGB
                                                                                                  width:width
                                                                                                 height:height
                                                                                              mipmapped:YES];
            descriptor.usage = MTLTextureUsageShaderRead;
            descriptor.storageMode = MTLStorageModeShared;
            id<MTLTexture> texture = [_device newTextureWithDescriptor:descriptor];
            if (texture == nil || _queue == nil)
                return nil;
            [texture replaceRegion:MTLRegionMake2D(0, 0, width, height)
                       mipmapLevel:0
                         withBytes:texels.data()
                       bytesPerRow:width * sizeof(uint32_t)];
            id<MTLCommandBuffer> commandBuffer = [_queue commandBuffer];
            id<MTLBlitCommandEncoder> blit = [commandBuffer blitCommandEncoder];
            [blit generateMipmapsForTexture:texture];
            [blit endEncoding];
            [commandBuffer commit];
            return texture;
        }

        void Run(cp_layer_renderer_t layer, ar_device_t arDevice)
        {
            // Progressive immersion presents only through a drawable render context, which needs the layered layout
            if (cp_layer_renderer_configuration_get_layout(cp_layer_renderer_get_configuration(layer))
                != cp_layer_renderer_layout_layered)
            {
                LogError(@"The headset offered no layered layout, which progressive immersion needs: not drawing");
                return;
            }

            ar_session_t session = ar_session_create_with_device(arDevice);
            ar_world_tracking_configuration_t configuration = ar_world_tracking_configuration_create();
            ar_world_tracking_provider_t worldTracking = ar_world_tracking_provider_create(configuration);
            ar_data_providers_t providers = ar_data_providers_create();
            ar_data_providers_add_data_provider(providers, worldTracking);
            ar_session_run(session, providers);

            LogInfo(@"Headset connected");
            uint64_t frames = 0;
            for (;;)
            {
                @autoreleasepool
                {
                    cp_layer_renderer_state state = cp_layer_renderer_get_state(layer);
                    if (state == cp_layer_renderer_state_invalidated)
                        break;
                    if (state == cp_layer_renderer_state_paused)
                    {
                        cp_layer_renderer_wait_until_running(layer);
                        continue;
                    }

                    cp_frame_t frame = cp_layer_renderer_query_next_frame(layer);
                    if (frame == nullptr)
                        continue;
                    cp_frame_timing_t timing = cp_frame_predict_timing(frame);
                    if (timing == nullptr)
                        continue;
                    cp_frame_start_update(frame);
                    cp_frame_end_update(frame);
                    cp_time_wait_until(cp_frame_timing_get_optimal_input_time(timing));

                    cp_drawable_array_t drawables = cp_frame_query_drawables(frame);
                    size_t drawableCount = cp_drawable_array_get_count(drawables);
                    // The space is closing: a frame without drawables takes no submission
                    if (drawableCount == 0)
                        continue;

                    cp_frame_start_submission(frame);
                    id<MTLCommandBuffer> commandBuffer = [_queue commandBuffer];
                    UpdateFrame(commandBuffer);
                    for (size_t i = 0; i < drawableCount; i++)
                    {
                        Draw(cp_drawable_array_get_drawable(drawables, i), worldTracking, commandBuffer);
                    }
                    [commandBuffer commit];
                    cp_frame_end_submission(frame);

                    if (frames++ == 0)
                        LogInfo(@"First frame for the headset");
                }
            }

            // Let frames in flight release their slots before the game stops submitting
            id<MTLCommandBuffer> last = [_queue commandBuffer];
            [last commit];
            [last waitUntilCompleted];
            ar_session_stop(session);
            LogInfo([NSString stringWithFormat:@"Headset disconnected after %llu frames", frames]);
        }

    private:
        // Takes the newest frame from the game, when there is a new one, and colours its flat layer
        void UpdateFrame(id<MTLCommandBuffer> commandBuffer)
        {
            int slotIndex = -1;
            id<MTLTexture> indices;
            Drawing::GamePalette palette;
            {
                std::lock_guard lock(gFramesMutex);
                if (gNewestSlot >= 0 && gSlots[gNewestSlot].sequence != _shownSequence)
                {
                    slotIndex = gNewestSlot;
                    FrameSlot& slot = gSlots[slotIndex];
                    slot.readers++;
                    indices = slot.indices;
                    _lights = slot.hasLights ? slot.lights : _noLights;
                    _lightPalette = slot.lightPalette;
                    palette = slot.palette;
                    _pointer = slot.pointer;
                    _pointerShown = slot.pointerShown;
                    _shownSequence = slot.sequence;
                }
            }
            if (slotIndex < 0)
                return;

            [commandBuffer addCompletedHandler:^(id<MTLCommandBuffer>) {
              std::lock_guard lock(gFramesMutex);
              gSlots[slotIndex].readers--;
            }];

            ColourFlat(commandBuffer, indices, palette);
        }

        // The flat layer in colour
        void ColourFlat(id<MTLCommandBuffer> commandBuffer, id<MTLTexture> indices, const Drawing::GamePalette& palette)
        {
            if (_flat == nil || _flat.width != indices.width || _flat.height != indices.height)
            {
                MTLTextureDescriptor* descriptor = [MTLTextureDescriptor
                    texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm_sRGB
                                                 width:indices.width
                                                height:indices.height
                                             mipmapped:YES];
                descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
                descriptor.storageMode = MTLStorageModePrivate;
                _flat = [_device newTextureWithDescriptor:descriptor];
            }

            MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor new];
            pass.colorAttachments[0].texture = _flat;
            pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            id<MTLRenderCommandEncoder> encoder = [commandBuffer renderCommandEncoderWithDescriptor:pass];
            [encoder setRenderPipelineState:_flatPipeline];
            [encoder setFragmentTexture:indices atIndex:0];
            [encoder setFragmentTexture:_lights atIndex:1];
            [encoder setFragmentBytes:palette.data() length:sizeof(palette) atIndex:0];
            [encoder setFragmentBytes:_lightPalette.data() length:sizeof(_lightPalette) atIndex:1];
            const FlatLayers layers = { _lights != _noLights };
            [encoder setFragmentBytes:&layers length:sizeof(layers) atIndex:2];
            [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            [encoder endEncoding];

            id<MTLBlitCommandEncoder> blit = [commandBuffer blitCommandEncoder];
            [blit generateMipmapsForTexture:_flat];
            [blit endEncoding];
        }

        // Upright, facing the head, ahead of it and above its height: the head's position and heading only. Its
        // model's z is in metres.
        static simd_float4x4 ScreenModel(simd_float4x4 head, float aspect)
        {
            Heading heading = HeadingOf(head);
            simd_float3 up = { 0, 1, 0 };
            simd_float3 centre = heading.position + heading.forward * kScreenDistance + up * kScreenRise;
            return simd_float4x4{ {
                simd_make_float4(heading.right * kScreenWidth, 0),
                simd_make_float4(up * (kScreenWidth / aspect), 0),
                simd_make_float4(-heading.forward, 0),
                simd_make_float4(centre, 1),
            } };
        }

        // A layer's pipeline for the drawable's formats
        id<MTLRenderPipelineState> LayerPipeline(NSString* vertex, NSString* fragment, Blending blending,
                                                 MTLPixelFormat colour, MTLPixelFormat depth)
        {
            NSString* key = [NSString stringWithFormat:@"%@/%lu/%lu", fragment, static_cast<unsigned long>(colour),
                                                       static_cast<unsigned long>(depth)];
            id<MTLRenderPipelineState> pipeline = _layerPipelines[key];
            if (pipeline == nil)
            {
                pipeline = MakePipeline(vertex, fragment, colour, depth, blending);
                if (pipeline != nil)
                    _layerPipelines[key] = pipeline;
            }
            return pipeline;
        }

        // A flat layer over a rectangle of the frame (in its uv), z metres in front of the surface
        void EncodeOverlay(id<MTLRenderCommandEncoder> encoder, simd_float4x4 modelViewProjection, uint32_t slice,
                           id<MTLTexture> texture, simd_float4 rect, float z)
        {
            OverlayUniforms uniforms = { modelViewProjection, rect, z, slice };
            [encoder setVertexBytes:&uniforms length:sizeof(uniforms) atIndex:0];
            [encoder setFragmentTexture:texture atIndex:0];
            [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
        }

        // The screen for one view, once placed: the flat layer and the pointer in front of it
        void EncodeScene(id<MTLRenderCommandEncoder> encoder, simd_float4x4 viewProjection, uint32_t slice,
                         MTLPixelFormat colourFormat, MTLPixelFormat depthFormat)
        {
            if (!_placed || _flat == nil)
                return;
            const simd_float2 frameSize = { static_cast<float>(_flat.width), static_cast<float>(_flat.height) };
            const simd_float4x4 model = ScreenModel(_placedFor, frameSize.x / frameSize.y);
            const simd_float4x4 modelViewProjection = simd_mul(viewProjection, model);
            [encoder setCullMode:MTLCullModeNone];

            id<MTLRenderPipelineState> overlay = LayerPipeline(@"overlay_vertex", @"overlay_fragment",
                                                               Blending::premultiplied, colourFormat, depthFormat);
            if (overlay == nil)
                return;
            [encoder setRenderPipelineState:overlay];
            [encoder setDepthStencilState:_alwaysState];
            [encoder setFragmentSamplerState:_sampler atIndex:0];
            EncodeOverlay(encoder, modelViewProjection, slice, _flat, simd_make_float4(0, 0, 1, 1), 0);
            if (_pointerShown)
            {
                // As large as the arrow the game's frame had stamped on it
                const float scale = std::max(1.0f, std::floor(frameSize.y / 540));
                const simd_float2 topLeft = _pointer / frameSize;
                const simd_float2 size = simd_make_float2(kArrowColumns, kArrowRows) * scale / frameSize;
                EncodeOverlay(encoder, modelViewProjection, slice, _pointerTexture,
                              simd_make_float4(topLeft, topLeft + size), kPointerLift);
            }
        }

        void Draw(cp_drawable_t drawable, ar_world_tracking_provider_t worldTracking, id<MTLCommandBuffer> commandBuffer)
        {
            cp_frame_timing_t timing = cp_drawable_get_frame_timing(drawable);
            ar_device_anchor_t anchor = ar_device_anchor_create();
            CFTimeInterval presentation = cp_time_to_cf_time_interval(cp_frame_timing_get_presentation_time(timing));
            bool tracked = ar_world_tracking_provider_query_device_anchor_at_timestamp(worldTracking, presentation, anchor)
                == ar_device_anchor_query_status_success;
            simd_float4x4 head = tracked ? ar_anchor_get_origin_from_anchor_transform(anchor) : matrix_identity_float4x4;
            // Before the render context, which uses it; none while the head is not tracked yet
            cp_drawable_set_device_anchor(drawable, tracked ? anchor : nil);
            if (tracked && !_placed)
            {
                _placedFor = head;
                _placed = true;
            }

            size_t viewCount = cp_drawable_get_view_count(drawable);
            size_t textureCount = cp_drawable_get_texture_count(drawable);
            size_t rateMapCount = cp_drawable_get_rasterization_rate_map_count(drawable);
            // Draws the compositor's own effects (the edge of progressive immersion) and ends the pass; a drawable
            // of a progressive space cannot be presented without one
            cp_drawable_render_context_t renderContext = cp_drawable_add_render_context(drawable, commandBuffer);
            // The layered layout (Run): one texture with a slice a view
            for (size_t t = 0; t < textureCount; t++)
            {
                id<MTLTexture> colour = cp_drawable_get_color_texture(drawable, t);
                id<MTLTexture> depth = cp_drawable_get_depth_texture(drawable, t);
                MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor new];
                // The render context draws into the drawable's own colour attachment
                pass.supportColorAttachmentMapping = YES;
                pass.colorAttachments[0].texture = colour;
                pass.colorAttachments[0].loadAction = MTLLoadActionClear;
                pass.colorAttachments[0].storeAction = MTLStoreActionStore;
                // The room shows around the screen (progressive immersion)
                pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
                pass.depthAttachment.texture = depth;
                pass.depthAttachment.loadAction = MTLLoadActionClear;
                pass.depthAttachment.storeAction = MTLStoreActionStore;
                pass.depthAttachment.clearDepth = 0;
                pass.renderTargetArrayLength = viewCount; // as the render context requires
                if (t < rateMapCount)
                    pass.rasterizationRateMap = cp_drawable_get_rasterization_rate_map(drawable, t);

                id<MTLRenderCommandEncoder> encoder = [commandBuffer renderCommandEncoderWithDescriptor:pass];
                for (size_t v = 0; v < viewCount; v++)
                {
                    cp_view_t view = cp_drawable_get_view(drawable, v);
                    cp_view_texture_map_t map = cp_view_get_view_texture_map(view);
                    if (cp_view_texture_map_get_texture_index(map) != t)
                        continue;

                    simd_float4x4 eye = simd_mul(head, cp_view_get_transform(view));
                    simd_float4x4 viewProjection = simd_mul(
                        cp_drawable_compute_projection(drawable, cp_axis_direction_convention_right_up_back, v),
                        simd_inverse(eye));
                    [encoder setViewport:cp_view_texture_map_get_viewport(map)];
                    EncodeScene(encoder, viewProjection, static_cast<uint32_t>(cp_view_texture_map_get_slice_index(map)),
                                colour.pixelFormat, depth.pixelFormat);
                }
                cp_drawable_render_context_end_encoding(renderContext, encoder); // ends the encoder
            }
            cp_drawable_encode_present(drawable, commandBuffer);
        }
    };

    struct API_AVAILABLE(macos(26.0)) RenderArguments
    {
        cp_layer_renderer_t layer;
        ar_device_t device;
    };

    API_AVAILABLE(macos(26.0)) void* RenderThread(void* argument)
    {
        pthread_setname_np("openrct2-visionpro");
        @autoreleasepool
        {
            RenderArguments* arguments = static_cast<RenderArguments*>(argument);
            cp_layer_renderer_t layer = arguments->layer;
            ar_device_t device = arguments->device;
            delete arguments;

            Renderer renderer;
            if (!renderer.Setup(cp_layer_renderer_get_device(layer)))
            {
                gRenderThreadRunning.store(false);
                return nullptr;
            }

            {
                std::lock_guard lock(gFramesMutex);
                gNewestSlot = -1;
            }
            gDevice = cp_layer_renderer_get_device(layer);
            gDrawing.store(true, std::memory_order_release);
            renderer.Run(layer, device);
            gDrawing.store(false, std::memory_order_release);
        }
        gRenderThreadRunning.store(false);
        return nullptr;
    }
} // namespace

void openrct2_visionpro_render(cp_layer_renderer_t layer, ar_device_t device)
{
    LogInfo(@"Headset layer received");
    if (gDrawing.load())
    {
        LogError(@"A second headset layer while one is drawn for: ignored");
        return;
    }
    auto* arguments = new RenderArguments{ layer, device };
    gRenderThreadRunning.store(true);
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_set_qos_class_np(&attributes, QOS_CLASS_USER_INTERACTIVE, 0);
    pthread_t thread;
    if (pthread_create(&thread, &attributes, RenderThread, arguments) != 0)
    {
        LogError(@"No render thread for the headset");
        gRenderThreadRunning.store(false);
        delete arguments;
        return;
    }
    pthread_detach(thread);
}

bool openrct2_visionpro_is_drawing(void)
{
    return gDrawing.load();
}

void openrct2_visionpro_scene_added(void)
{
    gSceneAdded = true;
}

void openrct2_visionpro_space_closed(void)
{
    gSpaceClosed.store(true);
}

void openrct2_visionpro_log(bool error, const char* message)
{
    NSString* text = @(message);
    error ? LogError(text) : LogInfo(text);
}

namespace OpenRCT2::Ui::VisionPro
{
    static void RecordPointer(FrameSlot& slot, uint32_t width, uint32_t height);

    void Install()
    {
        openrct2_visionpro_install_menu();
    }

    void RunScene()
    {
        // A wait longer than zero: a zero-timeout poll returns before the before-waiting observers run. It returns
        // as soon as a source fires, and at most a millisecond later otherwise.
        if (gSceneAdded)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.001, true);
    }

    bool IsDrawing()
    {
        return IsActive();
    }

    void Shutdown()
    {
        if (!gSceneAdded)
            return;
        // The game loop no longer runs the scene: run it here until the space has closed and the render thread has
        // let go of its layer
        const bool open = gRenderThreadRunning.load();
        if (open)
            LogInfo(@"Closing the headset's space before quitting");
        gSpaceClosed.store(false);
        openrct2_visionpro_close_space();
        const CFAbsoluteTime deadline = CFAbsoluteTimeGetCurrent() + 3;
        while ((!gSpaceClosed.load() || gRenderThreadRunning.load()) && CFAbsoluteTimeGetCurrent() < deadline)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
        if (!gSpaceClosed.load() || gRenderThreadRunning.load())
            LogError(@"The headset's space did not close before quitting");
        else if (open)
            LogInfo(@"The headset's space closed");
    }

    // A frame-sized texture the game writes and the headset reads
    static bool EnsureTexture(
        id<MTLTexture> __strong& texture, uint32_t width, uint32_t height, MTLPixelFormat format = MTLPixelFormatR8Uint)
    {
        if (texture != nil && texture.width == width && texture.height == height && texture.device == gDevice
            && texture.pixelFormat == format)
            return true;
        MTLTextureDescriptor* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                                              width:width
                                                                                             height:height
                                                                                          mipmapped:NO];
        descriptor.usage = MTLTextureUsageShaderRead;
        descriptor.storageMode = MTLStorageModeShared;
        texture = [gDevice newTextureWithDescriptor:descriptor];
        return texture != nil;
    }

    void SubmitFrame(
        const Drawing::PaletteIndex* bits, uint32_t width, uint32_t height, uint32_t stride,
        const Drawing::GamePalette& palette, const uint8_t* lights)
    {
        if (width == 0 || height == 0 || !IsDrawing())
            return;

        int slotIndex = -1;
        {
            std::lock_guard lock(gFramesMutex);
            for (int i = 0; i < kSlotCount; i++)
            {
                if (i != gNewestSlot && gSlots[i].readers == 0)
                {
                    slotIndex = i;
                    break;
                }
            }
        }
        // Every other slot is still read by the headset: it gets the next frame instead
        if (slotIndex < 0)
            return;

        // No one reads a slot that is neither the newest nor has readers: written outside the lock
        @autoreleasepool
        {
            FrameSlot& slot = gSlots[slotIndex];
            if (!EnsureTexture(slot.indices, width, height))
                return;
            [slot.indices replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0 withBytes:bits bytesPerRow:stride];

            slot.hasLights = lights != nullptr && EnsureTexture(slot.lights, width, height, MTLPixelFormatR8Unorm);
            if (slot.hasLights)
            {
                [slot.lights replaceRegion:MTLRegionMake2D(0, 0, width, height)
                               mipmapLevel:0
                                 withBytes:lights
                               bytesPerRow:width];
                slot.lightPalette = Drawing::LightFx::GetPalette();
            }

            slot.palette = palette;
            RecordPointer(slot, width, height);

            std::lock_guard lock(gFramesMutex);
            slot.sequence = ++gSequence;
            gNewestSlot = slotIndex;
        }
    }

    // The Mac's pointer, which is not in the game's frame (main thread)
    static void RecordPointer(FrameSlot& slot, uint32_t width, uint32_t height)
    {
        const CursorState* cursor = ContextGetCursorState();
        slot.pointerShown = cursor != nullptr && cursor->position.x >= 0 && cursor->position.y >= 0
            && cursor->position.x < static_cast<int32_t>(width) && cursor->position.y < static_cast<int32_t>(height);
        if (slot.pointerShown)
            slot.pointer = simd_make_float2(cursor->position.x, cursor->position.y);
    }
} // namespace OpenRCT2::Ui::VisionPro

#endif

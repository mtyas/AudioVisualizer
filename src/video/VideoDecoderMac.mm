#include "VideoDecoderMac.h"
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#include <algorithm>
#include <cmath>

// AVFoundation counterpart of the Media Foundation reader: decodes into small RGBA frames, stored bottom row first
bool decodeVideoWithAVFoundation (const char* path, int maxFrames, int maxW, int maxH, const std::function<bool()>& shouldStop, DecodedVideo& out)
{
    @autoreleasepool
    {
        AVURLAsset* asset = [AVURLAsset URLAssetWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: path]] options: nil];
       #pragma clang diagnostic push
       #pragma clang diagnostic ignored "-Wdeprecated-declarations"
        AVAssetTrack* track = [[asset tracksWithMediaType: AVMediaTypeVideo] firstObject]; // on a worker thread, so waiting is fine
       #pragma clang diagnostic pop
        AVAssetReader* reader = track != nil ? [AVAssetReader assetReaderWithAsset: asset error: nil] : nil;
        if (reader == nil)
            return false;
        AVAssetReaderTrackOutput* output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack: track
            outputSettings: @{ (id) kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
        output.alwaysCopiesSampleData = NO;
        if (! [reader canAddOutput: output])
            return false;
        [reader addOutput: output];
        if (! [reader startReading])
            return false;

        // Phone videos are stored sideways with a rotation
        const auto m = track.preferredTransform;
        const int quarterTurns = m.b > 0.5 ? 1 : m.a < -0.5 ? 2 : m.b < -0.5 ? 3 : 0;
        out.fps = track.nominalFrameRate > 0.0f ? track.nominalFrameRate : 30.0f;

        while ((int) out.frames.size() < maxFrames && ! shouldStop())
        {
            @autoreleasepool
            {
                CMSampleBufferRef sample = [output copyNextSampleBuffer];
                if (sample == nullptr)
                    break;
                if (CVImageBufferRef image = CMSampleBufferGetImageBuffer (sample))
                {
                    CVPixelBufferLockBaseAddress (image, kCVPixelBufferLock_ReadOnly);
                    const int srcW = (int) CVPixelBufferGetWidth (image), srcH = (int) CVPixelBufferGetHeight (image);
                    const auto stride = CVPixelBufferGetBytesPerRow (image);
                    const auto* raw = static_cast<const uint8_t*> (CVPixelBufferGetBaseAddress (image));
                    const int shownW = quarterTurns % 2 ? srcH : srcW, shownH = quarterTurns % 2 ? srcW : srcH;
                    if (out.width == 0)
                    {
                        const double s = std::min ({ 1.0, (double) maxW / shownW, (double) maxH / shownH });
                        out.width = std::max (1, (int) std::lround (shownW * s));
                        out.height = std::max (1, (int) std::lround (shownH * s));
                    }
                    auto rgba = std::make_shared<std::vector<uint8_t>> ((size_t) out.width * (size_t) out.height * 4);
                    auto* dst = rgba->data();
                    for (int y = 0; y < out.height; ++y)
                        for (int x = 0; x < out.width; ++x, dst += 4)
                        {
                            const int px = x * shownW / out.width, py = (out.height - 1 - y) * shownH / out.height;
                            int sx = px, sy = py;
                            if (quarterTurns == 1)      { sx = py; sy = srcH - 1 - px; }
                            else if (quarterTurns == 2) { sx = srcW - 1 - px; sy = srcH - 1 - py; }
                            else if (quarterTurns == 3) { sx = srcW - 1 - py; sy = px; }
                            const auto* p = raw + (size_t) sy * stride + (size_t) sx * 4;
                            dst[0] = p[2]; dst[1] = p[1]; dst[2] = p[0]; dst[3] = 255;
                        }
                    CVPixelBufferUnlockBaseAddress (image, kCVPixelBufferLock_ReadOnly);
                    out.frames.push_back (std::move (rgba));
                }
                CFRelease (sample);
            }
        }
        [reader cancelReading];
        return ! out.frames.empty();
    }
}

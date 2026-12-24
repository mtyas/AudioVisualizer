#include "VideoWriter.h"
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <deque>

namespace
{
juce::String textOf (NSError* e)
{
    return e != nil ? juce::String::fromUTF8 ([[e localizedDescription] UTF8String]) : juce::String ("The video could not be written");
}

class MacVideoWriter final : public VideoWriter
{
public:
    MacVideoWriter (const juce::File& file, const VideoSettings& s, juce::String& openError) : settings (s)
    {
        @autoreleasepool
        {
            file.deleteFile(); // the save dialog has asked already; AVAssetWriter doesn't replace files
            NSError* e = nil;
            NSURL* url = [NSURL fileURLWithPath: [NSString stringWithUTF8String: file.getFullPathName().toRawUTF8()]];
            const bool mp4 = s.format == VideoSettings::H264 || s.format == VideoSettings::Hevc;
            writer = [[AVAssetWriter alloc] initWithURL: url fileType: mp4 ? AVFileTypeMPEG4 : AVFileTypeQuickTimeMovie error: &e];
            if (writer == nil) { openError = textOf (e); return; }

            NSString* codec = s.format == VideoSettings::H264 ? AVVideoCodecTypeH264
                            : s.format == VideoSettings::Hevc ? AVVideoCodecTypeHEVC
                            : s.format == VideoSettings::ProRes422 ? AVVideoCodecTypeAppleProRes422HQ : AVVideoCodecTypeAppleProRes4444;
            NSMutableDictionary* video = [NSMutableDictionary dictionaryWithDictionary: @{
                AVVideoCodecKey: codec, AVVideoWidthKey: @(s.width), AVVideoHeightKey: @(s.height),
                AVVideoColorPropertiesKey: @{ AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2,
                                              AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2,
                                              AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2 } }];
            if (mp4)
            {
                // Generous: this kind of picture (grain, thin lines, fast motion) is hard to compress
                const double bitsPerPixel = s.format == VideoSettings::H264 ? 0.2 : 0.13;
                video[AVVideoCompressionPropertiesKey] = @{ AVVideoAverageBitRateKey: @(bitsPerPixel * s.width * s.height * s.fps),
                                                            AVVideoExpectedSourceFrameRateKey: @(s.fps),
                                                            AVVideoMaxKeyFrameIntervalKey: @(s.fps * 2) };
            }
            if (! [writer canApplyOutputSettings: video forMediaType: AVMediaTypeVideo])
            {
                openError = "This computer can't encode this size in this format";
                return;
            }
            videoInput = [[AVAssetWriterInput alloc] initWithMediaType: AVMediaTypeVideo outputSettings: video];
            videoInput.expectsMediaDataInRealTime = NO;
            adaptor = [[AVAssetWriterInputPixelBufferAdaptor alloc] initWithAssetWriterInput: videoInput sourcePixelBufferAttributes: @{
                (id) kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
                (id) kCVPixelBufferWidthKey: @(s.width), (id) kCVPixelBufferHeightKey: @(s.height),
                (id) kCVPixelBufferIOSurfacePropertiesKey: @{} }];

            AudioChannelLayout layout {};
            layout.mChannelLayoutTag = kAudioChannelLayoutTag_Stereo;
            NSData* layoutData = [NSData dataWithBytes: &layout length: offsetof (AudioChannelLayout, mChannelDescriptions)];
            const double rate = mp4 ? juce::jmin (48000.0, s.sampleRate) : s.sampleRate; // AAC stops at 48 kHz
            NSDictionary* audio = mp4
                ? @{ AVFormatIDKey: @(kAudioFormatMPEG4AAC), AVSampleRateKey: @(rate), AVNumberOfChannelsKey: @2,
                     AVChannelLayoutKey: layoutData, AVEncoderBitRateKey: @(rate < 44100.0 ? 128000 : 256000) }
                : @{ AVFormatIDKey: @(kAudioFormatLinearPCM), AVSampleRateKey: @(rate), AVNumberOfChannelsKey: @2,
                     AVChannelLayoutKey: layoutData, AVLinearPCMBitDepthKey: @24, AVLinearPCMIsFloatKey: @NO,
                     AVLinearPCMIsBigEndianKey: @NO, AVLinearPCMIsNonInterleaved: @NO };
            audioInput = [[AVAssetWriterInput alloc] initWithMediaType: AVMediaTypeAudio outputSettings: audio];
            audioInput.expectsMediaDataInRealTime = NO;

            AudioStreamBasicDescription d {};
            d.mSampleRate = s.sampleRate;
            d.mFormatID = kAudioFormatLinearPCM;
            d.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
            d.mBytesPerPacket = d.mBytesPerFrame = 8;
            d.mFramesPerPacket = 1;
            d.mChannelsPerFrame = 2;
            d.mBitsPerChannel = 32;
            CMAudioFormatDescriptionCreate (kCFAllocatorDefault, &d, sizeof (layout), &layout, 0, nullptr, nullptr, &audioFormat);

            if (! [writer canAddInput: videoInput] || ! [writer canAddInput: audioInput]) { openError = "This format isn't available here"; return; }
            [writer addInput: videoInput];
            [writer addInput: audioInput];
            if (! [writer startWriting]) { openError = textOf (writer.error); return; }
            [writer startSessionAtSourceTime: kCMTimeZero];
            open = true;
        }
    }

    ~MacVideoWriter() override
    {
        if (writer != nil && writer.status == AVAssetWriterStatusWriting)
            [writer cancelWriting]; // also removes the unfinished file
        for (auto sample : waitingAudio) CFRelease (sample);
        if (audioFormat != nullptr) CFRelease (audioFormat);
        [adaptor release];
        [videoInput release];
        [audioInput release];
        [writer release];
    }

    bool isOpen() const { return open; }
    void abort() override { aborted = true; }

    bool writeFrame (const juce::uint8* row, std::ptrdiff_t stride) override
    {
        @autoreleasepool
        {
            if (! waitForVideo())
                return false;
            CVPixelBufferRef pixels = nullptr;
            if (CVPixelBufferPoolCreatePixelBuffer (kCFAllocatorDefault, adaptor.pixelBufferPool, &pixels) != kCVReturnSuccess)
                return false;
            CVPixelBufferLockBaseAddress (pixels, 0);
            auto* out = static_cast<juce::uint8*> (CVPixelBufferGetBaseAddress (pixels));
            const auto outStride = CVPixelBufferGetBytesPerRow (pixels);
            for (int y = 0; y < settings.height; ++y, row += stride, out += outStride)
                std::memcpy (out, row, (size_t) settings.width * 4);
            CVPixelBufferUnlockBaseAddress (pixels, 0);
            if (settings.transparent)
                if (@available (macOS 10.15, *))
                    CVBufferSetAttachment (pixels, kCVImageBufferAlphaChannelModeKey, kCVImageBufferAlphaChannelMode_PremultipliedAlpha, kCVAttachmentMode_ShouldPropagate);
            const bool ok = [adaptor appendPixelBuffer: pixels withPresentationTime: CMTimeMake (frame++, settings.fps)];
            CVPixelBufferRelease (pixels);
            return ok;
        }
    }

    bool writeAudio (const float* left, const float* right, int n) override
    {
        if (n <= 0)
            return true;
        @autoreleasepool
        {
            CMBlockBufferRef block = nullptr;
            const size_t bytes = (size_t) n * 8;
            if (CMBlockBufferCreateWithMemoryBlock (kCFAllocatorDefault, nullptr, bytes, kCFAllocatorDefault, nullptr, 0, bytes,
                                                    kCMBlockBufferAssureMemoryNowFlag, &block) != noErr)
                return false;
            char* data = nullptr;
            CMBlockBufferGetDataPointer (block, 0, nullptr, nullptr, &data);
            auto* out = reinterpret_cast<float*> (data);
            for (int i = 0; i < n; ++i)
            {
                out[2 * i] = juce::jlimit (-1.0f, 1.0f, left[i]);
                out[2 * i + 1] = juce::jlimit (-1.0f, 1.0f, right[i]);
            }
            CMSampleBufferRef sample = nullptr;
            CMAudioSampleBufferCreateReadyWithPacketDescriptions (kCFAllocatorDefault, block, audioFormat, n,
                                                                  CMTimeMake (samples, (int32_t) settings.sampleRate), nullptr, &sample);
            samples += n;
            CFRelease (block);
            if (sample == nullptr)
                return false;
            waitingAudio.push_back (sample);
            return passOnAudio();
        }
    }

    void allAudioWritten() override { audioComplete = true; passOnAudio(); }

    bool finish() override
    {
        @autoreleasepool
        {
            [videoInput markAsFinished];
            audioComplete = true;
            if (! waitUntil ([this] { return passOnAudio() && audioClosed; }))
                return false;
            dispatch_semaphore_t done = dispatch_semaphore_create (0);
            [writer finishWritingWithCompletionHandler: ^{ dispatch_semaphore_signal (done); }];
            dispatch_semaphore_wait (done, DISPATCH_TIME_FOREVER);
            dispatch_release (done);
            return writer.status == AVAssetWriterStatusCompleted;
        }
    }

    juce::String getError() const override { return textOf (writer.error); }

private:
    // The file interleaves sound and picture, so each input can refuse data until the other has caught up
    bool passOnAudio()
    {
        bool ok = true;
        while (ok && ! waitingAudio.empty() && audioInput.readyForMoreMediaData)
        {
            ok = [audioInput appendSampleBuffer: waitingAudio.front()];
            CFRelease (waitingAudio.front());
            waitingAudio.pop_front();
        }
        if (ok && audioComplete && ! audioClosed && waitingAudio.empty())
        {
            [audioInput markAsFinished]; // or the picture would wait for more sound
            audioClosed = true;
        }
        return ok;
    }
    bool waitForVideo() { return waitUntil ([this] { passOnAudio(); return (bool) videoInput.readyForMoreMediaData; }); }

    template <typename Fn>
    bool waitUntil (Fn&& ready)
    {
        for (int ms = 0; writer.status == AVAssetWriterStatusWriting && ! aborted && ms < 30000; ++ms)
        {
            if (ready())
                return true;
            juce::Thread::sleep (1);
        }
        return false;
    }

    const VideoSettings settings;
    AVAssetWriter* writer = nil;
    AVAssetWriterInput* videoInput = nil;
    AVAssetWriterInput* audioInput = nil;
    AVAssetWriterInputPixelBufferAdaptor* adaptor = nil;
    CMAudioFormatDescriptionRef audioFormat = nullptr;
    juce::int64 frame = 0, samples = 0;
    std::deque<CMSampleBufferRef> waitingAudio;
    std::atomic<bool> aborted { false };
    bool open = false, audioComplete = false, audioClosed = false;
};
} // namespace

std::unique_ptr<VideoWriter> createMacVideoWriter (const juce::File& file, const VideoSettings& s, juce::String& error)
{
    auto w = std::make_unique<MacVideoWriter> (file, s, error);
    if (w->isOpen())
        return w;
    return {};
}

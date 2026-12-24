#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

struct DecodedVideo
{
    std::vector<std::shared_ptr<const std::vector<uint8_t>>> frames;
    int width = 0, height = 0;
    float fps = 30.0f;
};

bool decodeVideoWithAVFoundation (const char* path, int maxFrames, int maxW, int maxH, const std::function<bool()>& shouldStop, DecodedVideo& out);

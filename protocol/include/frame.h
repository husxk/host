#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

constexpr std::size_t frame_prefix_size = 8;
constexpr std::size_t max_json_size     = 1024 * 1024;
constexpr std::size_t max_payload_size  = 1024 * 1024;

struct Frame
{
    std::string       json;
    std::vector<char> payload;
};

bool                             frame_fits(const Frame &frame);
std::optional<std::vector<char>> encode_frame(const Frame &frame);

class FrameDecoder
{
public:
    enum class Status
    {
        Ready,
        Incomplete,
        TooLarge,
    };

    void   feed(const char *data, std::size_t n);
    Status next(Frame &frame);

private:
    std::vector<char> buffer;
};

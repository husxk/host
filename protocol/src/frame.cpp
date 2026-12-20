#include "frame.h"

#include <cstdint>

namespace
{

void put_u32(std::vector<char> &out, std::uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
    {
        out.push_back(static_cast<char>((value >> shift) & 0xff));
    }
}

std::uint32_t get_u32(const char *in)
{
    std::uint32_t value = 0;

    for (int i = 0; i < 4; ++i)
    {
        value |= static_cast<std::uint32_t>(static_cast<unsigned char>(in[i])) << (8 * i);
    }

    return value;
}

} // namespace

bool frame_fits(const Frame &frame)
{
    return frame.json.size() <= max_json_size && frame.payload.size() <= max_payload_size;
}

std::optional<std::vector<char>> encode_frame(const Frame &frame)
{
    if (!frame_fits(frame))
    {
        return std::nullopt;
    }

    std::vector<char> out;

    out.reserve(frame_prefix_size + frame.json.size() + frame.payload.size());

    put_u32(out, static_cast<std::uint32_t>(frame.json.size()));
    put_u32(out, static_cast<std::uint32_t>(frame.payload.size()));

    out.insert(out.end(), frame.json.begin(), frame.json.end());
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());

    return out;
}

void FrameDecoder::feed(const char *data, std::size_t n)
{
    this->buffer.insert(this->buffer.end(), data, data + n);
}

FrameDecoder::Status FrameDecoder::next(Frame &frame)
{
    if (this->buffer.size() < frame_prefix_size)
    {
        return Status::Incomplete;
    }

    const std::size_t json_size    = get_u32(this->buffer.data());
    const std::size_t payload_size = get_u32(this->buffer.data() + 4);

    if (json_size > max_json_size || payload_size > max_payload_size)
    {
        return Status::TooLarge;
    }

    const std::size_t total = frame_prefix_size + json_size + payload_size;

    if (this->buffer.size() < total)
    {
        return Status::Incomplete;
    }

    const auto json_begin    = this->buffer.begin() + frame_prefix_size;
    const auto payload_begin = json_begin + json_size;
    const auto payload_end   = payload_begin + payload_size;

    frame.json.assign(json_begin, payload_begin);
    frame.payload.assign(payload_begin, payload_end);
    this->buffer.erase(this->buffer.begin(), payload_end);

    return Status::Ready;
}

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "frame.h"

using Bytes  = std::vector<char>;
using Status = FrameDecoder::Status;

namespace
{

Bytes encode(const Frame &frame)
{
    const std::optional<Bytes> bytes = encode_frame(frame);

    EXPECT_TRUE(bytes.has_value());

    return bytes.value_or(Bytes {});
}

} // namespace

TEST(FrameTest, EncodeWritesLittleEndianPrefix)
{
    const Bytes bytes = encode(Frame {std::string(0x0102, 'j'), Bytes(0x03, 'p')});

    ASSERT_EQ(bytes.size(), frame_prefix_size + 0x0102 + 0x03);
    EXPECT_EQ(Bytes(bytes.begin(), bytes.begin() + frame_prefix_size), (Bytes {0x02, 0x01, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00}));
    EXPECT_EQ(bytes[frame_prefix_size], 'j');
    EXPECT_EQ(bytes.back(), 'p');
}

TEST(FrameTest, RoundTrip)
{
    const Bytes  bytes = encode(Frame {"{\"cmd\":\"ls\"}", {'a', '\0', 'b'}});
    FrameDecoder decoder;
    Frame        frame;

    decoder.feed(bytes.data(), bytes.size());

    ASSERT_EQ(decoder.next(frame), Status::Ready);
    EXPECT_EQ(frame.json, "{\"cmd\":\"ls\"}");
    EXPECT_EQ(frame.payload, (Bytes {'a', '\0', 'b'}));
    EXPECT_EQ(decoder.next(frame), Status::Incomplete);
}

TEST(FrameTest, EmptyPayload)
{
    const Bytes  bytes = encode(Frame {"{}", {}});
    FrameDecoder decoder;
    Frame        frame {"old", {'x'}};

    decoder.feed(bytes.data(), bytes.size());

    ASSERT_EQ(decoder.next(frame), Status::Ready);
    EXPECT_EQ(frame.json, "{}");
    EXPECT_TRUE(frame.payload.empty());
}

TEST(FrameTest, IncompletePrefix)
{
    const Bytes  bytes = encode(Frame {"{}", {}});
    FrameDecoder decoder;
    Frame        frame;

    decoder.feed(bytes.data(), frame_prefix_size - 1);

    EXPECT_EQ(decoder.next(frame), Status::Incomplete);
}

TEST(FrameTest, IncompleteBody)
{
    const Bytes  bytes = encode(Frame {"{}", {'a', 'b'}});
    FrameDecoder decoder;
    Frame        frame;

    decoder.feed(bytes.data(), bytes.size() - 1);

    EXPECT_EQ(decoder.next(frame), Status::Incomplete);

    decoder.feed(bytes.data() + bytes.size() - 1, 1);

    ASSERT_EQ(decoder.next(frame), Status::Ready);
    EXPECT_EQ(frame.payload, (Bytes {'a', 'b'}));
}

TEST(FrameTest, SplitByteByByte)
{
    const Bytes  bytes = encode(Frame {"{}", {'a', 'b'}});
    FrameDecoder decoder;
    Frame        frame;
    int          ready = 0;

    for (const char byte : bytes)
    {
        decoder.feed(&byte, 1);

        if (decoder.next(frame) == Status::Ready)
        {
            ++ready;
        }
    }

    EXPECT_EQ(ready, 1);
    EXPECT_EQ(frame.json, "{}");
    EXPECT_EQ(frame.payload, (Bytes {'a', 'b'}));
}

TEST(FrameTest, TwoFramesInOneFeed)
{
    Bytes        bytes  = encode(Frame {"{\"n\":1}", {'a'}});
    const Bytes  second = encode(Frame {"{\"n\":2}", {'b'}});
    FrameDecoder decoder;
    Frame        frame;

    bytes.insert(bytes.end(), second.begin(), second.end());
    decoder.feed(bytes.data(), bytes.size());

    ASSERT_EQ(decoder.next(frame), Status::Ready);
    EXPECT_EQ(frame.json, "{\"n\":1}");
    EXPECT_EQ(frame.payload, (Bytes {'a'}));

    ASSERT_EQ(decoder.next(frame), Status::Ready);
    EXPECT_EQ(frame.json, "{\"n\":2}");
    EXPECT_EQ(frame.payload, (Bytes {'b'}));

    EXPECT_EQ(decoder.next(frame), Status::Incomplete);
}

TEST(FrameTest, TooLargeJson)
{
    const Bytes  prefix {0x01, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00};
    FrameDecoder decoder;
    Frame        frame;

    decoder.feed(prefix.data(), prefix.size());

    EXPECT_EQ(decoder.next(frame), Status::TooLarge);
}

TEST(FrameTest, TooLargePayload)
{
    const Bytes  prefix {0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x10, 0x00};
    FrameDecoder decoder;
    Frame        frame;

    decoder.feed(prefix.data(), prefix.size());

    EXPECT_EQ(decoder.next(frame), Status::TooLarge);
}

TEST(FrameTest, FitsAtLimit)
{
    EXPECT_TRUE(frame_fits(Frame {std::string(max_json_size, 'j'), Bytes(max_payload_size, 'p')}));
}

TEST(FrameTest, DoesNotFitOverLimit)
{
    EXPECT_FALSE(frame_fits(Frame {std::string(max_json_size + 1, 'j'), {}}));
    EXPECT_FALSE(frame_fits(Frame {"{}", Bytes(max_payload_size + 1, 'p')}));
}

TEST(FrameTest, EncodeRejectsTooLarge)
{
    EXPECT_FALSE(encode_frame(Frame {std::string(max_json_size + 1, 'j'), {}}).has_value());
    EXPECT_FALSE(encode_frame(Frame {"{}", Bytes(max_payload_size + 1, 'p')}).has_value());
}

TEST(FrameTest, MaxSizeAccepted)
{
    const Bytes  bytes = encode(Frame {std::string(max_json_size, 'j'), Bytes(max_payload_size, 'p')});
    FrameDecoder decoder;
    Frame        frame;

    decoder.feed(bytes.data(), bytes.size());

    ASSERT_EQ(decoder.next(frame), Status::Ready);
    EXPECT_EQ(frame.json.size(), max_json_size);
    EXPECT_EQ(frame.payload.size(), max_payload_size);
}

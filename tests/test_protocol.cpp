#include <bit>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>
#include <gtest/gtest.h>

#include "core/protocol.hpp"

namespace
{
	template <typename T>
	void writeBigEndian(std::byte *dst, T value)
	{
		if constexpr (std::endian::native == std::endian::little)
		{
			value = std::byteswap(value);
		}
		std::memcpy(dst, &value, sizeof(T));
	}

	std::vector<std::byte> buildPacket(uint64_t deviceId, uint32_t sequenceId, std::string_view payload)
	{
		std::vector<std::byte> rawPacket(iot::core::ProtocolHeaderSize + payload.size());
		writeBigEndian<uint16_t>(rawPacket.data(), static_cast<uint16_t>(payload.size()));
		writeBigEndian<uint64_t>(rawPacket.data() + 2, deviceId);
		writeBigEndian<uint32_t>(rawPacket.data() + 10, sequenceId);
		std::memcpy(rawPacket.data() + iot::core::ProtocolHeaderSize, payload.data(), payload.size());
		return rawPacket;
	}
} // namespace

TEST(ProtocolParser, ValidPacket)
{
	using namespace iot::core;

	const auto rawPacket = buildPacket(0x123456789ABCDEF0, 42, "HELLO");

	const auto result = ProtocolParser::parseFrame(rawPacket);
	ASSERT_EQ(result.status, ParseStatus::Ok);
	ASSERT_EQ(result.bytesConsumed, rawPacket.size());
	ASSERT_TRUE(result.packet.has_value());
	ASSERT_EQ(result.packet->deviceId, 0x123456789ABCDEF0);
	ASSERT_EQ(result.packet->sequenceId, 42);
	ASSERT_EQ(result.packet->payloadAsString(), "HELLO");

	const auto view = ProtocolParser::parse(rawPacket);
	ASSERT_TRUE(view.has_value());
	ASSERT_EQ(view->payloadAsString(), "HELLO");
}

TEST(ProtocolParser, IncompleteHeader)
{
	using namespace iot::core;

	std::vector<std::byte> truncated(ProtocolHeaderSize - 1);
	const auto result = ProtocolParser::parseFrame(truncated);
	EXPECT_EQ(result.status, ParseStatus::Incomplete);
	EXPECT_FALSE(result.packet.has_value());
}

TEST(ProtocolParser, IncompletePayload)
{
	using namespace iot::core;

	auto rawPacket = buildPacket(1, 2, "HELLO");
	rawPacket.pop_back();

	const auto result = ProtocolParser::parseFrame(rawPacket);
	EXPECT_EQ(result.status, ParseStatus::Incomplete);
	EXPECT_FALSE(result.packet.has_value());
}

TEST(ProtocolParser, InvalidPayloadLength)
{
	using namespace iot::core;

	std::vector<std::byte> rawPacket(ProtocolHeaderSize);
	writeBigEndian<uint16_t>(rawPacket.data(), static_cast<uint16_t>(MaxPayloadSize + 1));

	const auto result = ProtocolParser::parseFrame(rawPacket);
	EXPECT_EQ(result.status, ParseStatus::InvalidLength);
	EXPECT_FALSE(result.packet.has_value());
}

TEST(ProtocolParser, MultipleFramesInBuffer)
{
	using namespace iot::core;

	auto first = buildPacket(0x11, 1, "ONE");
	auto second = buildPacket(0x22, 2, "TWO");

	std::vector<std::byte> stream = first;
	stream.insert(stream.end(), second.begin(), second.end());

	const auto res1 = ProtocolParser::parseFrame(stream);
	ASSERT_EQ(res1.status, ParseStatus::Ok);
	ASSERT_EQ(res1.bytesConsumed, first.size());
	ASSERT_EQ(res1.packet->deviceId, 0x11);
	ASSERT_EQ(res1.packet->payloadAsString(), "ONE");

	const auto res2 = ProtocolParser::parseFrame(std::span<const std::byte>(stream).subspan(res1.bytesConsumed));
	ASSERT_EQ(res2.status, ParseStatus::Ok);
	ASSERT_EQ(res2.bytesConsumed, second.size());
	ASSERT_EQ(res2.packet->deviceId, 0x22);
	ASSERT_EQ(res2.packet->payloadAsString(), "TWO");
}

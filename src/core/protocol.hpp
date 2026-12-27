#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>

namespace iot::core
{
	// Wire format (big-endian):
	// [ payloadLength: uint16 ][ deviceId: uint64 ][ sequenceId: uint32 ][ payload: N bytes ]
	constexpr std::size_t ProtocolHeaderSize = 14;
	constexpr uint16_t MaxPayloadSize = 4096;

	namespace detail
	{
		/**
		 * @brief Reads a big-endian value from a byte buffer.
		 * @tparam T Type of the value to read.
		 * @param src Pointer to the source byte buffer.
		 * @return Value of type T read from the buffer.
		 */
		template <typename T>
		[[nodiscard]] inline T readBigEndian(const std::byte *src) noexcept
		{
			T value{};
			std::memcpy(&value, src, sizeof(T));
			if constexpr (std::endian::native == std::endian::little)
			{
				return std::byteswap(value);
			}
			return value;
		}
	} // namespace detail

	/**
	 * @brief Zero-copy Protocol packet view referencing raw socket memory.
	 */
	struct ProtocolPacketView
	{
		/**
		 * @brief Device identifier of the packet.
		 */
		uint64_t deviceId{0};
		
		/**
		 * @brief Sequence identifier of the packet.
		 */
		uint32_t sequenceId{0};
		
		/**
		 * @brief Payload of the packet.
		 */
		std::span<const std::byte> payload;

		/**
		 * @brief Returns the payload as a string view.
		 */
		[[nodiscard]] std::string_view payloadAsString() const noexcept
		{
			return std::string_view(reinterpret_cast<const char *>(payload.data()), payload.size());
		}
	};

	/**
	 * @brief Status codes for parsing a protocol frame.
	 */
	enum class ParseStatus
	{
		Ok,
		Incomplete,
		InvalidLength
	};

	/**
	 * @brief Result of parsing a protocol frame.
	 */
	struct ParseResult
	{
		/**
		 * @brief Status of the parse operation.
		 */
		ParseStatus status{ParseStatus::Incomplete};
		
		/**
		 * @brief Parsed protocol packet, if available.
		 */
		std::optional<ProtocolPacketView> packet{};

		/**
		 * @brief Number of bytes consumed from the buffer.
		 */
		std::size_t bytesConsumed{0};
	};

	/**
	 * @brief Parser for the custom protocol frames.
	 */
	class ProtocolParser
	{
	public:
		/**
		 * @brief Parses a single length-prefixed binary frame from a byte stream buffer.
		 * @param buffer Non-owning view over incoming stream memory.
		 * @return ParseResult indicating success, incomplete data, or invalid frame length.
		 */
		[[nodiscard]] static ParseResult parseFrame(std::span<const std::byte> buffer) noexcept
		{
			if (buffer.size() < ProtocolHeaderSize)
			{
				return ParseResult{.status = ParseStatus::Incomplete};
			}

			const uint16_t payloadLength = detail::readBigEndian<uint16_t>(buffer.data());
			if (payloadLength > MaxPayloadSize)
			{
				return ParseResult{.status = ParseStatus::InvalidLength};
			}

			const std::size_t frameSize = ProtocolHeaderSize + static_cast<std::size_t>(payloadLength);
			if (buffer.size() < frameSize)
			{
				return ParseResult{.status = ParseStatus::Incomplete};
			}

			const uint64_t deviceId = detail::readBigEndian<uint64_t>(buffer.data() + 2);
			const uint32_t sequenceId = detail::readBigEndian<uint32_t>(buffer.data() + 10);

			return ParseResult{
				.status = ParseStatus::Ok,
				.packet = ProtocolPacketView{
					.deviceId = deviceId,
					.sequenceId = sequenceId,
					.payload = buffer.subspan(ProtocolHeaderSize, payloadLength)
				},
				.bytesConsumed = frameSize
			};
		}

		/**
		 * @brief Parses a complete binary frame in zero-copy mode from a memory buffer.
		 * @param buffer Non-owning view over incoming packet memory.
		 * @return std::optional<ProtocolPacketView> non-nullopt if valid frame found.
		 */
		[[nodiscard]] static std::optional<ProtocolPacketView> parse(const std::span<const std::byte> &buffer) noexcept
		{
			return parseFrame(buffer).packet;
		}
	};

} // namespace iot::core
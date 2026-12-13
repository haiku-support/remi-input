/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_COMMON_WIRE_H
#define HAIKURIME_COMMON_WIRE_H


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Types.h"


namespace haikurime {
namespace wire {


constexpr uint16_t kProtocolVersion = 1;
constexpr uint32_t kMagic = 0x4d495248;	/* 'H', 'R', 'I', 'M' */
constexpr size_t kHeaderSize = 48;

enum class MessageType : uint8_t {
	kHello			= 1,
	kHelloReply		= 2,
	kKey			= 3,
	kKeyReply		= 4,
	kActivate		= 5,
	kDeactivate		= 6,
	kPing			= 7,
	kPong			= 8,
	kShutdown		= 9,
	kStatus			= 10,
	kAnchor			= 11,
	kCancel			= 12,
	kSelect			= 13,
	kSelectReply	= 14,
};

enum WireFlags : uint8_t {
	kFlagReply		= 0x01,
	kFlagUrgent		= 0x02,
};


struct Message {
	uint16_t				version = kProtocolVersion;
	MessageType				type = MessageType::kPing;
	uint8_t					flags = 0;
	uint64_t				requestId = 0;
	uint64_t				generation = 0;
	uint64_t				methodGeneration = 0;
	uint64_t				sessionToken = 0;
	std::vector<uint8_t>	payload;
};


struct KeyRequest {
	uint32_t	sequence = 0;
	uint32_t	keycode = 0;
	uint32_t	modifiers = 0;
	bool		released = false;
};


struct KeyReply {
	Error		error = Error::kOk;
	bool		consumed = false;
	bool		hasCommit = false;
	std::string	commit;
	bool		hasSnapshot = false;
	Snapshot	snapshot;
};


struct Anchor {
	float	x = 0;
	float	y = 0;
	float	height = 0;
};


struct SelectRequest {
	int32_t	pageNumber = 0;
	int32_t	index = 0;
};


struct HelloReply {
	bool		ready = false;
	Error		error = Error::kUnavailable;
	std::string	engineVersion;
	uint64_t	generation = 0;
};


class Writer {
public:
	void U8(uint8_t value);
	void U16(uint16_t value);
	void U32(uint32_t value);
	void U64(uint64_t value);
	void I32(int32_t value);
	void Bool(bool value);
	void String(const std::string& value);
	void Bytes(const uint8_t* data, size_t size);

	const std::vector<uint8_t>& Data() const { return fData; }
	std::vector<uint8_t>& Data() { return fData; }

private:
	std::vector<uint8_t> fData;
};


class Reader {
public:
	Reader(const uint8_t* data, size_t size)
		: fData(data), fSize(size), fOffset(0) {}

	Error U8(uint8_t& value);
	Error U16(uint16_t& value);
	Error U32(uint32_t& value);
	Error U64(uint64_t& value);
	Error I32(int32_t& value);
	Error Bool(bool& value);
	Error String(std::string& value, size_t maxBytes);
	Error Skip(size_t size);

	size_t Remaining() const { return fSize - fOffset; }
	size_t Offset() const { return fOffset; }
	bool AtEnd() const { return fOffset == fSize; }

private:
	Error Need(size_t size);

	const uint8_t*	fData;
	size_t			fSize;
	size_t			fOffset;
};


/*! Serializes the complete frame (header plus payload). */
Error Encode(const Message& message, std::vector<uint8_t>& out);

/*! Parses and validates a complete frame. Rejects bad magic, unsupported
	versions, inconsistent or oversized payload lengths and trailing bytes.
*/
Error Decode(const uint8_t* data, size_t size, Message& out);

/*! Checks that a reply belongs to the request and engine generation that
	are currently valid. */
Error ValidateReply(const Message& reply, uint64_t requestId,
	uint64_t generation, size_t expectedPayloadLimit
		= limits::kMaxWirePayloadBytes);

Error EncodeKeyRequest(const KeyRequest& request, std::vector<uint8_t>& out);
Error DecodeKeyRequest(const Message& message, KeyRequest& out);

Error EncodeKeyReply(const KeyReply& reply, std::vector<uint8_t>& out);
Error DecodeKeyReply(const Message& message, KeyReply& out);

Error EncodeHelloReply(const HelloReply& reply, std::vector<uint8_t>& out);
Error DecodeHelloReply(const Message& message, HelloReply& out);

/*! Activate/Deactivate/Ping replies carry only an error code. */
Error EncodePong(Error error, std::vector<uint8_t>& out);
Error DecodePong(const Message& message, Error& error);

Error EncodeAnchor(const Anchor& anchor, std::vector<uint8_t>& out);
Error DecodeAnchor(const Message& message, Anchor& anchor);

Error EncodeSelectRequest(const SelectRequest& request,
	std::vector<uint8_t>& out);
Error DecodeSelectRequest(const Message& message, SelectRequest& out);

Error EncodeSnapshot(const Snapshot& snapshot, Writer& writer);
Error DecodeSnapshot(Reader& reader, Snapshot& snapshot);

Error EncodeComposition(const Composition& composition, Writer& writer);
Error DecodeComposition(Reader& reader, Composition& composition);


} // namespace wire
} // namespace haikurime


#endif // HAIKURIME_COMMON_WIRE_H

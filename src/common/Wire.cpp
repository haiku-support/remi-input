/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "Wire.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Utf8.h"


namespace haikurime {
namespace wire {


namespace {


bool
IsKnownType(MessageType type)
{
	switch (type) {
		case MessageType::kHello:
		case MessageType::kHelloReply:
		case MessageType::kKey:
		case MessageType::kKeyReply:
		case MessageType::kActivate:
		case MessageType::kDeactivate:
		case MessageType::kPing:
		case MessageType::kPong:
		case MessageType::kShutdown:
		case MessageType::kStatus:
		case MessageType::kAnchor:
		case MessageType::kCancel:
		case MessageType::kSelect:
		case MessageType::kSelectReply:
			return true;
	}
	return false;
}


bool
IsValidString(const std::string& value, size_t maxBytes)
{
	return value.size() <= maxBytes && utf8::IsValid(value);
}


} // namespace


void
Writer::U8(uint8_t value)
{
	fData.push_back(value);
}


void
Writer::U16(uint16_t value)
{
	fData.push_back(static_cast<uint8_t>(value & 0xff));
	fData.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
}


void
Writer::U32(uint32_t value)
{
	for (int i = 0; i < 4; i++)
		fData.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xff));
}


void
Writer::U64(uint64_t value)
{
	for (int i = 0; i < 8; i++)
		fData.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xff));
}


void
Writer::I32(int32_t value)
{
	U32(static_cast<uint32_t>(value));
}


void
Writer::Bool(bool value)
{
	U8(value ? 1 : 0);
}


void
Writer::String(const std::string& value)
{
	U32(static_cast<uint32_t>(value.size()));
	Bytes(reinterpret_cast<const uint8_t*>(value.data()), value.size());
}


void
Writer::Bytes(const uint8_t* data, size_t size)
{
	fData.insert(fData.end(), data, data + size);
}


Error
Reader::Need(size_t size)
{
	if (size > fSize - fOffset)
		return Error::kProtocolError;
	return Error::kOk;
}


Error
Reader::U8(uint8_t& value)
{
	Error error = Need(1);
	if (error != Error::kOk)
		return error;
	value = fData[fOffset++];
	return Error::kOk;
}


Error
Reader::U16(uint16_t& value)
{
	Error error = Need(2);
	if (error != Error::kOk)
		return error;
	value = static_cast<uint16_t>(fData[fOffset])
		| static_cast<uint16_t>(fData[fOffset + 1]) << 8;
	fOffset += 2;
	return Error::kOk;
}


Error
Reader::U32(uint32_t& value)
{
	Error error = Need(4);
	if (error != Error::kOk)
		return error;
	value = 0;
	for (int i = 0; i < 4; i++)
		value |= static_cast<uint32_t>(fData[fOffset + i]) << (i * 8);
	fOffset += 4;
	return Error::kOk;
}


Error
Reader::U64(uint64_t& value)
{
	Error error = Need(8);
	if (error != Error::kOk)
		return error;
	value = 0;
	for (int i = 0; i < 8; i++)
		value |= static_cast<uint64_t>(fData[fOffset + i]) << (i * 8);
	fOffset += 8;
	return Error::kOk;
}


Error
Reader::I32(int32_t& value)
{
	uint32_t raw;
	Error error = U32(raw);
	if (error != Error::kOk)
		return error;
	value = static_cast<int32_t>(raw);
	return Error::kOk;
}


Error
Reader::Bool(bool& value)
{
	uint8_t raw;
	Error error = U8(raw);
	if (error != Error::kOk)
		return error;
	if (raw > 1)
		return Error::kProtocolError;
	value = raw == 1;
	return Error::kOk;
}


Error
Reader::String(std::string& value, size_t maxBytes)
{
	uint32_t length;
	Error error = U32(length);
	if (error != Error::kOk)
		return error;
	if (length > maxBytes)
		return Error::kTooLarge;
	if (length > Remaining())
		return Error::kProtocolError;
	value.assign(reinterpret_cast<const char*>(fData + fOffset), length);
	fOffset += length;
	if (!utf8::IsValid(value))
		return Error::kProtocolError;
	return Error::kOk;
}


Error
Reader::Skip(size_t size)
{
	Error error = Need(size);
	if (error != Error::kOk)
		return error;
	fOffset += size;
	return Error::kOk;
}


Error
Encode(const Message& message, std::vector<uint8_t>& out)
{
	if (!IsKnownType(message.type))
		return Error::kInvalidArgument;
	if (message.payload.size() > limits::kMaxWirePayloadBytes)
		return Error::kTooLarge;

	Writer writer;
	writer.U32(kMagic);
	writer.U16(message.version);
	writer.U8(static_cast<uint8_t>(message.type));
	writer.U8(message.flags);
	writer.U64(message.requestId);
	writer.U64(message.generation);
	writer.U64(message.methodGeneration);
	writer.U64(message.sessionToken);
	writer.U32(static_cast<uint32_t>(message.payload.size()));
	writer.U32(0);
	writer.Bytes(message.payload.data(), message.payload.size());

	out = writer.Data();
	return Error::kOk;
}


Error
Decode(const uint8_t* data, size_t size, Message& out)
{
	if (data == NULL || size < kHeaderSize)
		return Error::kProtocolError;

	Reader reader(data, size);
	uint32_t magic;
	uint16_t version;
	uint8_t type;
	uint8_t flags;
	uint64_t requestId;
	uint64_t generation;
	uint64_t methodGeneration;
	uint64_t sessionToken;
	uint32_t payloadLength;
	uint32_t reserved;

	if (reader.U32(magic) != Error::kOk || magic != kMagic)
		return Error::kProtocolError;
	if (reader.U16(version) != Error::kOk)
		return Error::kProtocolError;
	if (version != kProtocolVersion)
		return Error::kVersionMismatch;
	if (reader.U8(type) != Error::kOk || !IsKnownType(
			static_cast<MessageType>(type))) {
		return Error::kProtocolError;
	}
	if (reader.U8(flags) != Error::kOk
		|| reader.U64(requestId) != Error::kOk
		|| reader.U64(generation) != Error::kOk
		|| reader.U64(methodGeneration) != Error::kOk
		|| reader.U64(sessionToken) != Error::kOk
		|| reader.U32(payloadLength) != Error::kOk
		|| reader.U32(reserved) != Error::kOk) {
		return Error::kProtocolError;
	}

	if (payloadLength > limits::kMaxWirePayloadBytes)
		return Error::kTooLarge;
	if (size != kHeaderSize + payloadLength)
		return Error::kProtocolError;

	out.version = version;
	out.type = static_cast<MessageType>(type);
	out.flags = flags;
	out.requestId = requestId;
	out.generation = generation;
	out.methodGeneration = methodGeneration;
	out.sessionToken = sessionToken;
	out.payload.assign(data + kHeaderSize, data + size);
	return Error::kOk;
}


Error
ValidateReply(const Message& reply, uint64_t requestId, uint64_t generation,
	size_t expectedPayloadLimit)
{
	if ((reply.flags & kFlagReply) == 0)
		return Error::kProtocolError;
	if (reply.requestId != requestId || reply.generation != generation)
		return Error::kStale;
	if (reply.payload.size() > expectedPayloadLimit)
		return Error::kTooLarge;
	return Error::kOk;
}


Error
EncodeKeyRequest(const KeyRequest& request, std::vector<uint8_t>& out)
{
	Writer writer;
	writer.U32(request.sequence);
	writer.U32(request.keycode);
	writer.U32(request.modifiers);
	writer.U8(request.released ? 1 : 0);
	out = writer.Data();
	return Error::kOk;
}


Error
DecodeKeyRequest(const Message& message, KeyRequest& out)
{
	Reader reader(message.payload.data(), message.payload.size());
	uint8_t released;
	if (reader.U32(out.sequence) != Error::kOk
		|| reader.U32(out.keycode) != Error::kOk
		|| reader.U32(out.modifiers) != Error::kOk
		|| reader.U8(released) != Error::kOk
		|| released > 1
		|| !reader.AtEnd()) {
		return Error::kProtocolError;
	}
	out.released = released == 1;
	return Error::kOk;
}


Error
EncodeComposition(const Composition& composition, Writer& writer)
{
	if (!IsValidString(composition.preedit, limits::kMaxPreeditBytes))
		return Error::kInvalidArgument;

	const int32_t length = static_cast<int32_t>(composition.preedit.size());
	int32_t cursor = std::min(std::max(composition.cursorByte, 0), length);
	int32_t selectionStart
		= std::min(std::max(composition.selectionStartByte, 0), length);
	int32_t selectionEnd
		= std::min(std::max(composition.selectionEndByte, 0), length);
	cursor = static_cast<int32_t>(utf8::ClampToBoundary(
		composition.preedit, cursor));
	selectionStart = static_cast<int32_t>(utf8::ClampToBoundary(
		composition.preedit, selectionStart));
	selectionEnd = static_cast<int32_t>(utf8::ClampToBoundary(
		composition.preedit, selectionEnd));
	if (selectionStart > selectionEnd)
		std::swap(selectionStart, selectionEnd);

	writer.String(composition.preedit);
	writer.I32(cursor);
	writer.I32(selectionStart);
	writer.I32(selectionEnd);
	return Error::kOk;
}


Error
DecodeComposition(Reader& reader, Composition& composition)
{
	if (reader.String(composition.preedit, limits::kMaxPreeditBytes)
			!= Error::kOk) {
		return Error::kProtocolError;
	}
	if (reader.I32(composition.cursorByte) != Error::kOk
		|| reader.I32(composition.selectionStartByte) != Error::kOk
		|| reader.I32(composition.selectionEndByte) != Error::kOk) {
		return Error::kProtocolError;
	}

	const int32_t length = static_cast<int32_t>(composition.preedit.size());
	composition.cursorByte = std::min(std::max(
		composition.cursorByte, 0), length);
	composition.selectionStartByte = std::min(std::max(
		composition.selectionStartByte, 0), length);
	composition.selectionEndByte = std::min(std::max(
		composition.selectionEndByte, 0), length);
	composition.cursorByte = static_cast<int32_t>(utf8::ClampToBoundary(
		composition.preedit, composition.cursorByte));
	composition.selectionStartByte = static_cast<int32_t>(
		utf8::ClampToBoundary(composition.preedit,
			composition.selectionStartByte));
	composition.selectionEndByte = static_cast<int32_t>(
		utf8::ClampToBoundary(composition.preedit,
			composition.selectionEndByte));
	if (composition.selectionStartByte > composition.selectionEndByte)
		std::swap(composition.selectionStartByte,
			composition.selectionEndByte);
	return Error::kOk;
}


Error
EncodeAnchor(const Anchor& anchor, std::vector<uint8_t>& out)
{
	Writer writer;
	uint32_t x, y, height;
	memcpy(&x, &anchor.x, sizeof(float));
	memcpy(&y, &anchor.y, sizeof(float));
	memcpy(&height, &anchor.height, sizeof(float));
	writer.U32(x);
	writer.U32(y);
	writer.U32(height);
	out = writer.Data();
	return Error::kOk;
}


Error
DecodeAnchor(const Message& message, Anchor& anchor)
{
	Reader reader(message.payload.data(), message.payload.size());
	uint32_t x, y, height;
	if (reader.U32(x) != Error::kOk || reader.U32(y) != Error::kOk
		|| reader.U32(height) != Error::kOk || !reader.AtEnd()) {
		return Error::kProtocolError;
	}
	memcpy(&anchor.x, &x, sizeof(float));
	memcpy(&anchor.y, &y, sizeof(float));
	memcpy(&anchor.height, &height, sizeof(float));
	if (!std::isfinite(anchor.x) || !std::isfinite(anchor.y)
		|| !std::isfinite(anchor.height) || anchor.height < 0
		|| anchor.height > 1000
		|| std::fabs(anchor.x) > 100000 || std::fabs(anchor.y) > 100000) {
		return Error::kInvalidArgument;
	}
	return Error::kOk;
}


Error
EncodeSelectRequest(const SelectRequest& request, std::vector<uint8_t>& out)
{
	if (request.pageNumber < 0 || request.index < 0
		|| request.index > static_cast<int32_t>(limits::kMaxCandidates)) {
		return Error::kInvalidArgument;
	}
	Writer writer;
	writer.I32(request.pageNumber);
	writer.I32(request.index);
	out = writer.Data();
	return Error::kOk;
}


Error
DecodeSelectRequest(const Message& message, SelectRequest& out)
{
	Reader reader(message.payload.data(), message.payload.size());
	if (reader.I32(out.pageNumber) != Error::kOk
		|| reader.I32(out.index) != Error::kOk
		|| out.pageNumber < 0 || out.index < 0
		|| out.index > static_cast<int32_t>(limits::kMaxCandidates)
		|| !reader.AtEnd()) {
		return Error::kProtocolError;
	}
	return Error::kOk;
}


Error
EncodeSnapshot(const Snapshot& snapshot, Writer& writer)
{
	Error error = EncodeComposition(snapshot.composition, writer);
	if (error != Error::kOk)
		return error;

	if (snapshot.menu.candidates.size() > limits::kMaxCandidates)
		return Error::kTooLarge;
	if (!IsValidString(snapshot.menu.selectKeys,
			limits::kMaxSelectKeysBytes)) {
		return Error::kInvalidArgument;
	}

	writer.I32(snapshot.menu.pageSize);
	writer.I32(snapshot.menu.pageNumber);
	writer.Bool(snapshot.menu.isLastPage);
	writer.I32(snapshot.menu.highlighted);
	writer.String(snapshot.menu.selectKeys);
	writer.U16(static_cast<uint16_t>(snapshot.menu.candidates.size()));
	for (size_t i = 0; i < snapshot.menu.candidates.size(); i++) {
		const Candidate& candidate = snapshot.menu.candidates[i];
		if (!IsValidString(candidate.text, limits::kMaxCandidateBytes)
			|| !IsValidString(candidate.comment,
				limits::kMaxCandidateCommentBytes)
			|| !IsValidString(candidate.label, 64)) {
			return Error::kInvalidArgument;
		}
		writer.String(candidate.text);
		writer.String(candidate.comment);
		writer.String(candidate.label);
	}

	const SchemaStatus& status = snapshot.status;
	if (!IsValidString(status.schemaId, limits::kMaxSchemaIdBytes)
		|| !IsValidString(status.schemaName, limits::kMaxSchemaNameBytes)) {
		return Error::kInvalidArgument;
	}
	writer.String(status.schemaId);
	writer.String(status.schemaName);
	uint8_t bits = 0;
	if (status.isDisabled)
		bits |= 1 << 0;
	if (status.isComposing)
		bits |= 1 << 1;
	if (status.isAsciiMode)
		bits |= 1 << 2;
	if (status.isFullShape)
		bits |= 1 << 3;
	if (status.isSimplified)
		bits |= 1 << 4;
	if (status.isTraditional)
		bits |= 1 << 5;
	if (status.isAsciiPunctuation)
		bits |= 1 << 6;
	writer.U8(bits);
	return Error::kOk;
}


Error
DecodeSnapshot(Reader& reader, Snapshot& snapshot)
{
	Error error = DecodeComposition(reader, snapshot.composition);
	if (error != Error::kOk)
		return error;

	if (reader.I32(snapshot.menu.pageSize) != Error::kOk
		|| reader.I32(snapshot.menu.pageNumber) != Error::kOk
		|| reader.Bool(snapshot.menu.isLastPage) != Error::kOk
		|| reader.I32(snapshot.menu.highlighted) != Error::kOk) {
		return Error::kProtocolError;
	}
	if (reader.String(snapshot.menu.selectKeys,
			limits::kMaxSelectKeysBytes) != Error::kOk) {
		return Error::kProtocolError;
	}

	uint16_t count;
	if (reader.U16(count) != Error::kOk)
		return Error::kProtocolError;
	if (count > limits::kMaxCandidates)
		return Error::kTooLarge;

	snapshot.menu.candidates.clear();
	snapshot.menu.candidates.reserve(count);
	for (uint16_t i = 0; i < count; i++) {
		Candidate candidate;
		if (reader.String(candidate.text, limits::kMaxCandidateBytes)
				!= Error::kOk
			|| reader.String(candidate.comment,
					limits::kMaxCandidateCommentBytes) != Error::kOk
			|| reader.String(candidate.label, 64) != Error::kOk) {
			return Error::kProtocolError;
		}
		snapshot.menu.candidates.push_back(candidate);
	}

	SchemaStatus& status = snapshot.status;
	if (reader.String(status.schemaId, limits::kMaxSchemaIdBytes)
			!= Error::kOk
		|| reader.String(status.schemaName, limits::kMaxSchemaNameBytes)
			!= Error::kOk) {
		return Error::kProtocolError;
	}
	uint8_t bits;
	if (reader.U8(bits) != Error::kOk)
		return Error::kProtocolError;
	if ((bits & 0x80) != 0)
		return Error::kProtocolError;
	status.isDisabled = (bits & (1 << 0)) != 0;
	status.isComposing = (bits & (1 << 1)) != 0;
	status.isAsciiMode = (bits & (1 << 2)) != 0;
	status.isFullShape = (bits & (1 << 3)) != 0;
	status.isSimplified = (bits & (1 << 4)) != 0;
	status.isTraditional = (bits & (1 << 5)) != 0;
	status.isAsciiPunctuation = (bits & (1 << 6)) != 0;

	if (snapshot.menu.pageSize < 0)
		snapshot.menu.pageSize = 0;
	if (snapshot.menu.pageNumber < 0)
		snapshot.menu.pageNumber = 0;
	if (snapshot.menu.highlighted < 0
		|| static_cast<size_t>(snapshot.menu.highlighted)
			>= snapshot.menu.candidates.size()) {
		snapshot.menu.highlighted = 0;
	}
	return Error::kOk;
}


Error
EncodeKeyReply(const KeyReply& reply, std::vector<uint8_t>& out)
{
	if (!IsValidString(reply.commit, limits::kMaxCommitBytes))
		return Error::kInvalidArgument;
	if (reply.hasCommit != !reply.commit.empty())
		return Error::kInvalidArgument;

	Writer writer;
	writer.I32(static_cast<int32_t>(reply.error));
	writer.Bool(reply.consumed);
	writer.Bool(reply.hasCommit);
	writer.String(reply.commit);
	writer.Bool(reply.hasSnapshot);
	if (reply.hasSnapshot) {
		Error error = EncodeSnapshot(reply.snapshot, writer);
		if (error != Error::kOk)
			return error;
	}
	out = writer.Data();
	return Error::kOk;
}


Error
DecodeKeyReply(const Message& message, KeyReply& out)
{
	Reader reader(message.payload.data(), message.payload.size());
	int32_t error;
	if (reader.I32(error) != Error::kOk)
		return Error::kProtocolError;
	switch (static_cast<Error>(error)) {
		case Error::kOk:
		case Error::kInvalidArgument:
		case Error::kProtocolError:
		case Error::kVersionMismatch:
		case Error::kTimeout:
		case Error::kUnavailable:
		case Error::kStale:
		case Error::kTooLarge:
		case Error::kIoError:
		case Error::kEngineError:
		case Error::kCancelled:
			out.error = static_cast<Error>(error);
			break;
		default:
			return Error::kProtocolError;
	}

	if (reader.Bool(out.consumed) != Error::kOk
		|| reader.Bool(out.hasCommit) != Error::kOk
		|| reader.String(out.commit, limits::kMaxCommitBytes) != Error::kOk
		|| reader.Bool(out.hasSnapshot) != Error::kOk) {
		return Error::kProtocolError;
	}
	if (out.hasCommit && out.commit.empty())
		return Error::kProtocolError;
	if (!out.hasCommit && !out.commit.empty())
		return Error::kProtocolError;
	if (out.hasSnapshot) {
		Error errorCode = DecodeSnapshot(reader, out.snapshot);
		if (errorCode != Error::kOk)
			return errorCode;
	}
	if (!reader.AtEnd())
		return Error::kProtocolError;
	return Error::kOk;
}


Error
EncodeHelloReply(const HelloReply& reply, std::vector<uint8_t>& out)
{
	if (!IsValidString(reply.engineVersion, 64))
		return Error::kInvalidArgument;
	Writer writer;
	writer.Bool(reply.ready);
	writer.I32(static_cast<int32_t>(reply.error));
	writer.String(reply.engineVersion);
	writer.U64(reply.generation);
	out = writer.Data();
	return Error::kOk;
}


Error
DecodeHelloReply(const Message& message, HelloReply& out)
{
	Reader reader(message.payload.data(), message.payload.size());
	int32_t error;
	if (reader.Bool(out.ready) != Error::kOk
		|| reader.I32(error) != Error::kOk
		|| reader.String(out.engineVersion, 64) != Error::kOk
		|| reader.U64(out.generation) != Error::kOk
		|| !reader.AtEnd()) {
		return Error::kProtocolError;
	}
	switch (static_cast<Error>(error)) {
		case Error::kOk:
		case Error::kUnavailable:
		case Error::kEngineError:
		case Error::kIoError:
		case Error::kTimeout:
		case Error::kVersionMismatch:
		case Error::kProtocolError:
		case Error::kStale:
		case Error::kTooLarge:
		case Error::kInvalidArgument:
		case Error::kCancelled:
			out.error = static_cast<Error>(error);
			break;
		default:
			return Error::kProtocolError;
	}
	return Error::kOk;
}


Error
EncodePong(Error error, std::vector<uint8_t>& out)
{
	Writer writer;
	writer.I32(static_cast<int32_t>(error));
	out = writer.Data();
	return Error::kOk;
}


Error
DecodePong(const Message& message, Error& error)
{
	Reader reader(message.payload.data(), message.payload.size());
	int32_t value;
	if (reader.I32(value) != Error::kOk || !reader.AtEnd())
		return Error::kProtocolError;
	switch (static_cast<Error>(value)) {
		case Error::kOk:
		case Error::kInvalidArgument:
		case Error::kProtocolError:
		case Error::kVersionMismatch:
		case Error::kTimeout:
		case Error::kUnavailable:
		case Error::kStale:
		case Error::kTooLarge:
		case Error::kIoError:
		case Error::kEngineError:
		case Error::kCancelled:
			error = static_cast<Error>(value);
			return Error::kOk;
	}
	return Error::kProtocolError;
}


} // namespace wire
} // namespace haikurime

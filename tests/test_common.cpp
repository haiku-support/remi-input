/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "TestHarness.h"

#include "../src/common/BoundedQueue.h"
#include "../src/common/Types.h"
#include "../src/common/Utf8.h"
#include "../src/common/Wire.h"

#include <cmath>


using namespace haikurime;


namespace {


Snapshot
MakeSnapshot()
{
	Snapshot snapshot;
	snapshot.composition.preedit = "n\xc7\x90";	/* nǐ */
	snapshot.composition.cursorByte = 3;
	snapshot.composition.selectionStartByte = 0;
	snapshot.composition.selectionEndByte = 1;
	snapshot.status.schemaId = "luna_pinyin";
	snapshot.status.schemaName = "朙月拼音";
	snapshot.status.isComposing = true;
	snapshot.status.isAsciiMode = false;
	snapshot.status.isSimplified = true;
	snapshot.menu.pageSize = 5;
	snapshot.menu.pageNumber = 1;
	snapshot.menu.isLastPage = false;
	snapshot.menu.highlighted = 1;
	snapshot.menu.selectKeys = "12345";
	Candidate candidate;
	candidate.text = "你";
	candidate.comment = "ni";
	candidate.label = "1";
	snapshot.menu.candidates.push_back(candidate);
	candidate.text = "泥";
	snapshot.menu.candidates.push_back(candidate);
	return snapshot;
}


} // namespace


HAR_TEST(Utf8Validation)
{
	HAR_CHECK(utf8::IsValid(""));
	HAR_CHECK(utf8::IsValid("abc"));
	HAR_CHECK(utf8::IsValid("\xe4\xbd\xa0\xe5\xa5\xbd"));
	HAR_CHECK(utf8::IsValid("\xf0\x9f\x98\x80"));	/* emoji */
	HAR_CHECK(utf8::IsValid("\xf4\x8f\xbf\xbf"));	/* U+10FFFF */

	HAR_CHECK(!utf8::IsValid("\x80"));
	HAR_CHECK(!utf8::IsValid("\xc0\x80"));			/* overlong NUL */
	HAR_CHECK(!utf8::IsValid("\xe0\x80\x80"));		/* overlong */
	HAR_CHECK(!utf8::IsValid("\xed\xa0\x80"));		/* surrogate */
	HAR_CHECK(!utf8::IsValid("\xf4\x90\x80\x80"));	/* > U+10FFFF */
	HAR_CHECK(!utf8::IsValid("\xe4\xbd"));			/* truncated */

	size_t errorOffset = 0;
	HAR_CHECK(!utf8::IsValid("ab\xff", &errorOffset));
	HAR_CHECK_EQ(2u, errorOffset);
}


HAR_TEST(Utf8Offsets)
{
	const std::string text = "a\xc3\xa9\xf0\x9f\x98\x80";	/* a é 😀 */
	HAR_CHECK_EQ(3u, utf8::CharCount(text));
	HAR_CHECK_EQ(0u, utf8::ByteOffsetFromCharIndex(text, 0));
	HAR_CHECK_EQ(1u, utf8::ByteOffsetFromCharIndex(text, 1));
	HAR_CHECK_EQ(3u, utf8::ByteOffsetFromCharIndex(text, 2));
	HAR_CHECK_EQ(7u, utf8::ByteOffsetFromCharIndex(text, 3));
	HAR_CHECK_EQ(7u, utf8::ByteOffsetFromCharIndex(text, 99));

	HAR_CHECK(utf8::IsBoundary(text, 0));
	HAR_CHECK(utf8::IsBoundary(text, 1));
	HAR_CHECK(!utf8::IsBoundary(text, 2));
	HAR_CHECK(utf8::IsBoundary(text, 3));
	HAR_CHECK(!utf8::IsBoundary(text, 4));
	HAR_CHECK(utf8::IsBoundary(text, 7));
	HAR_CHECK_EQ(1u, utf8::ClampToBoundary(text, 2));
	HAR_CHECK_EQ(3u, utf8::ClampToBoundary(text, 5));

	std::string truncated;
	HAR_CHECK_EQ(3u, utf8::Truncate(text, 4, truncated));
	HAR_CHECK_EQ(3u, truncated.size());

	HAR_CHECK_EQ(std::string("\xe2\x82\xac"), utf8::Encode(0x20ac));
	HAR_CHECK_EQ(std::string(), utf8::Encode(0xd800));
	HAR_CHECK_EQ(std::string(), utf8::Encode(0x110000));
}


HAR_TEST(WireFrameRoundTrip)
{
	wire::Message message;
	message.type = wire::MessageType::kKey;
	message.requestId = 42;
	message.generation = 7;
	message.methodGeneration = 3;
	message.sessionToken = 9;
	message.payload.push_back(1);
	message.payload.push_back(2);

	std::vector<uint8_t> encoded;
	HAR_CHECK(wire::Encode(message, encoded) == Error::kOk);
	HAR_CHECK_EQ(wire::kHeaderSize + 2, encoded.size());

	wire::Message decoded;
	HAR_CHECK(wire::Decode(encoded.data(), encoded.size(), decoded)
		== Error::kOk);
	HAR_CHECK_EQ(wire::MessageType::kKey, decoded.type);
	HAR_CHECK_EQ(42u, decoded.requestId);
	HAR_CHECK_EQ(7u, decoded.generation);
	HAR_CHECK_EQ(3u, decoded.methodGeneration);
	HAR_CHECK_EQ(9u, decoded.sessionToken);
	HAR_CHECK_EQ(2u, decoded.payload.size());
}


HAR_TEST(WireRejectsMalformedFrames)
{
	wire::Message message;
	message.type = wire::MessageType::kPing;
	std::vector<uint8_t> encoded;
	HAR_CHECK(wire::Encode(message, encoded) == Error::kOk);

	wire::Message decoded;
	HAR_CHECK(wire::Decode(encoded.data(), encoded.size() - 1, decoded)
		== Error::kProtocolError);

	std::vector<uint8_t> extended = encoded;
	extended.push_back(0);
	HAR_CHECK(wire::Decode(extended.data(), extended.size(), decoded)
		== Error::kProtocolError);

	std::vector<uint8_t> badMagic = encoded;
	badMagic[0] = 'X';
	HAR_CHECK(wire::Decode(badMagic.data(), badMagic.size(), decoded)
		== Error::kProtocolError);

	std::vector<uint8_t> badVersion = encoded;
	badVersion[4] = 2;
	HAR_CHECK(wire::Decode(badVersion.data(), badVersion.size(), decoded)
		== Error::kVersionMismatch);

	std::vector<uint8_t> badType = encoded;
	badType[6] = 99;
	HAR_CHECK(wire::Decode(badType.data(), badType.size(), decoded)
		== Error::kProtocolError);

	HAR_CHECK(wire::Decode(encoded.data(), wire::kHeaderSize - 1, decoded)
		== Error::kProtocolError);

	wire::Message tooLarge;
	tooLarge.type = wire::MessageType::kKey;
	tooLarge.payload.assign(limits::kMaxWirePayloadBytes + 1, 0);
	HAR_CHECK(wire::Encode(tooLarge, encoded) == Error::kTooLarge);
}


HAR_TEST(WireKeyRequestRoundTrip)
{
	wire::KeyRequest request;
	request.sequence = 12;
	request.keycode = 0x61;
	request.modifiers = kRimeShiftMask | kRimeControlMask;
	request.released = true;

	std::vector<uint8_t> payload;
	HAR_CHECK(wire::EncodeKeyRequest(request, payload)
		== Error::kOk);

	wire::Message message;
	message.type = wire::MessageType::kKey;
	message.payload = payload;

	wire::KeyRequest decoded;
	HAR_CHECK(wire::DecodeKeyRequest(message, decoded) == Error::kOk);
	HAR_CHECK_EQ(12u, decoded.sequence);
	HAR_CHECK_EQ(0x61u, decoded.keycode);
	HAR_CHECK_EQ(static_cast<uint32_t>(kRimeShiftMask | kRimeControlMask),
		decoded.modifiers);
	HAR_CHECK(decoded.released);
}


HAR_TEST(WireKeyReplyRoundTrip)
{
	wire::KeyReply reply;
	reply.error = Error::kOk;
	reply.consumed = true;
	reply.hasCommit = true;
	reply.commit = "你好";
	reply.hasSnapshot = true;
	reply.snapshot = MakeSnapshot();

	std::vector<uint8_t> payload;
	HAR_CHECK(wire::EncodeKeyReply(reply, payload) == Error::kOk);

	wire::Message message;
	message.type = wire::MessageType::kKeyReply;
	message.payload = payload;

	wire::KeyReply decoded;
	HAR_CHECK(wire::DecodeKeyReply(message, decoded) == Error::kOk);
	HAR_CHECK(decoded.consumed);
	HAR_CHECK(decoded.hasCommit);
	HAR_CHECK_EQ(std::string("你好"), decoded.commit);
	HAR_CHECK(decoded.hasSnapshot);
	HAR_CHECK_EQ(std::string("n\xc7\x90"),
		decoded.snapshot.composition.preedit);
	HAR_CHECK_EQ(3, decoded.snapshot.composition.cursorByte);
	HAR_CHECK_EQ(1, decoded.snapshot.composition.selectionEndByte);
	HAR_CHECK_EQ(std::string("luna_pinyin"),
		decoded.snapshot.status.schemaId);
	HAR_CHECK_EQ(2u, decoded.snapshot.menu.candidates.size());
	HAR_CHECK_EQ(std::string("你"),
		decoded.snapshot.menu.candidates[0].text);
	HAR_CHECK_EQ(1, decoded.snapshot.menu.pageNumber);
}


HAR_TEST(WireClampsNonBoundaryOffsets)
{
	Composition composition;
	composition.preedit = "n\xc7\x90";	/* bytes: n, 0xc7, 0x90 */
	composition.cursorByte = 2;			/* inside ǐ */
	composition.selectionStartByte = 2;
	composition.selectionEndByte = 1;

	wire::Writer writer;
	HAR_CHECK(wire::EncodeComposition(composition, writer)
		== Error::kOk);

	wire::Reader reader(writer.Data().data(), writer.Data().size());
	Composition decoded;
	HAR_CHECK(wire::DecodeComposition(reader, decoded)
		== Error::kOk);
	HAR_CHECK_EQ(1, decoded.cursorByte);
	HAR_CHECK_EQ(1, decoded.selectionStartByte);
	HAR_CHECK_EQ(1, decoded.selectionEndByte);
}


HAR_TEST(WireRejectsInvalidProtocolPayloads)
{
	/* bool encoded as 2 */
	wire::Writer writer;
	writer.I32(static_cast<int32_t>(Error::kOk));
	writer.U8(2);
	writer.Bool(false);
	writer.String("");
	writer.Bool(false);

	wire::Message message;
	message.type = wire::MessageType::kKeyReply;
	message.payload = writer.Data();
	wire::KeyReply reply;
	HAR_CHECK(wire::DecodeKeyReply(message, reply)
		== Error::kProtocolError);

	/* invalid UTF-8 preedit */
	wire::KeyReply invalid;
	invalid.error = Error::kOk;
	invalid.hasSnapshot = true;
	invalid.snapshot.composition.preedit = "\xff";
	std::vector<uint8_t> payload;
	HAR_CHECK(wire::EncodeKeyReply(invalid, payload)
		== Error::kInvalidArgument);

	/* commit must not be present but empty */
	wire::KeyReply emptyCommit;
	emptyCommit.hasCommit = true;
	HAR_CHECK(wire::EncodeKeyReply(emptyCommit, payload)
		== Error::kInvalidArgument);
}


HAR_TEST(WireReplyGenerationCheck)
{
	wire::Message reply;
	reply.type = wire::MessageType::kKeyReply;
	reply.flags = wire::kFlagReply;
	reply.requestId = 5;
	reply.generation = 3;

	HAR_CHECK(wire::ValidateReply(reply, 5, 3) == Error::kOk);
	HAR_CHECK(wire::ValidateReply(reply, 5, 4) == Error::kStale);
	HAR_CHECK(wire::ValidateReply(reply, 6, 3) == Error::kStale);

	reply.flags = 0;
	HAR_CHECK(wire::ValidateReply(reply, 5, 3)
		== Error::kProtocolError);
}


HAR_TEST(WireHelloAndPong)
{
	wire::HelloReply hello;
	hello.ready = false;
	hello.error = Error::kUnavailable;
	hello.engineVersion = "1.18.0";
	hello.generation = 12;

	std::vector<uint8_t> payload;
	HAR_CHECK(wire::EncodeHelloReply(hello, payload) == Error::kOk);

	wire::Message message;
	message.type = wire::MessageType::kHelloReply;
	message.payload = payload;
	wire::HelloReply decoded;
	HAR_CHECK(wire::DecodeHelloReply(message, decoded) == Error::kOk);
	HAR_CHECK(!decoded.ready);
	HAR_CHECK(decoded.error == Error::kUnavailable);
	HAR_CHECK_EQ(std::string("1.18.0"), decoded.engineVersion);
	HAR_CHECK_EQ(12u, decoded.generation);

	std::vector<uint8_t> pong;
	HAR_CHECK(wire::EncodePong(Error::kStale, pong)
		== Error::kOk);
	message.type = wire::MessageType::kPong;
	message.payload = pong;
	Error error;
	HAR_CHECK(wire::DecodePong(message, error) == Error::kOk);
	HAR_CHECK(error == Error::kStale);
}


HAR_TEST(WireAnchorRoundTrip)
{
	wire::Anchor anchor;
	anchor.x = 321.25f;
	anchor.y = -48.5f;
	anchor.height = 18.0f;
	std::vector<uint8_t> payload;
	HAR_CHECK(wire::EncodeAnchor(anchor, payload) == Error::kOk);

	wire::Message message;
	message.type = wire::MessageType::kAnchor;
	message.payload = payload;
	wire::Anchor decoded;
	HAR_CHECK(wire::DecodeAnchor(message, decoded) == Error::kOk);
	HAR_CHECK(std::fabs(decoded.x - anchor.x) < 0.01f);
	HAR_CHECK(std::fabs(decoded.y - anchor.y) < 0.01f);
	HAR_CHECK(std::fabs(decoded.height - anchor.height) < 0.01f);
}


HAR_TEST(BoundedQueueFifo)
{
	BoundedQueue<int> queue(3);
	HAR_CHECK(queue.IsEmpty());
	HAR_CHECK(queue.Push(1));
	HAR_CHECK(queue.Push(2));
	HAR_CHECK(queue.Push(3));
	HAR_CHECK(!queue.Push(4));
	HAR_CHECK(queue.IsFull());

	int value = 0;
	HAR_CHECK(queue.Pop(value));
	HAR_CHECK_EQ(1, value);
	HAR_CHECK(queue.Push(4));
	HAR_CHECK(queue.Pop(value));
	HAR_CHECK_EQ(2, value);
	HAR_CHECK_EQ(2u, queue.Size());
}


HAR_TEST(BoundedQueueReplacingOldest)
{
	BoundedQueue<int> queue(2);
	HAR_CHECK(queue.PushReplacingOldest(1));
	HAR_CHECK(queue.PushReplacingOldest(2));
	HAR_CHECK(queue.PushReplacingOldest(3));

	int value = 0;
	HAR_CHECK(queue.Pop(value));
	HAR_CHECK_EQ(2, value);
	HAR_CHECK(queue.Pop(value));
	HAR_CHECK_EQ(3, value);
}


HAR_TEST(LatestValueCoalesces)
{
	LatestValue<std::string> slot;
	HAR_CHECK(!slot.HasValue());
	std::string value;
	HAR_CHECK(!slot.Take(value));
	slot.Set("a");
	slot.Set("b");
	HAR_CHECK(slot.HasValue());
	HAR_CHECK(slot.Take(value));
	HAR_CHECK_EQ(std::string("b"), value);
	HAR_CHECK(!slot.HasValue());
}

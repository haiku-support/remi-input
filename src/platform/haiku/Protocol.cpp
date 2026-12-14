/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "Protocol.h"

#include <math.h>
#include <OS.h>

#include <new>

#include <AppDefs.h>
#include <Input.h>
#include <String.h>

#include "../../common/Utf8.h"


namespace haikurime {
namespace haiku {


namespace {


constexpr int32 kMaxClauses = 256;
constexpr int32 kMaxKeyBytes = 64;
constexpr size_t kMaxLocationPoints = 4096;


BMessage*
_CreateEvent(int32 opcode)
{
	BMessage* message = new(std::nothrow) BMessage(B_INPUT_METHOD_EVENT);
	if (message == NULL)
		return NULL;
	if (message->AddInt32("be:opcode", opcode) != B_OK) {
		delete message;
		return NULL;
	}
	return message;
}


BMessage*
_CreateCommitKey(const std::string& text)
{
	BMessage* key = new(std::nothrow) BMessage(B_KEY_DOWN);
	if (key == NULL)
		return NULL;
	if (key->AddInt64("when", system_time()) != B_OK
		|| key->AddInt32("key", 0) != B_OK
		|| key->AddInt32("modifiers", 0) != B_OK) {
		delete key;
		return NULL;
	}
	uint8 states[16] = {};
	if (key->AddData("states", B_UINT8_TYPE, states, sizeof(states)) != B_OK
		|| key->AddString("bytes", text.c_str()) != B_OK) {
		delete key;
		return NULL;
	}
	for (size_t i = 0; i < text.size(); i++) {
		if (key->AddInt8("byte", static_cast<int8>(text[i])) != B_OK) {
			delete key;
			return NULL;
		}
	}
	if (!text.empty()) {
		key->AddInt32("raw_char", static_cast<uint32>(
			static_cast<uint8>(text[0]) & 0x7f));
	}
	return key;
}


} // namespace


BMessage*
CreateStarted(const BMessenger& replyTo, bool inlineOnly)
{
	if (!replyTo.IsValid())
		return NULL;

	BMessage* message = _CreateEvent(B_INPUT_METHOD_STARTED);
	if (message == NULL)
		return NULL;
	if (message->AddMessenger("be:reply_to", replyTo) != B_OK
		|| (inlineOnly
			&& message->AddBool("be:inline_only", true) != B_OK)) {
		delete message;
		return NULL;
	}
	return message;
}


BMessage*
CreateChanged(const Action& action)
{
	if (!utf8::IsValid(action.text)
		|| action.text.size() > limits::kMaxPreeditBytes) {
		return NULL;
	}
	if (action.confirmed
		&& action.text.size() > limits::kMaxCommitBytes) {
		return NULL;
	}

	BMessage* message = _CreateEvent(B_INPUT_METHOD_CHANGED);
	if (message == NULL)
		return NULL;

	const size_t length = action.text.size();
	int32_t selectionStart = action.selectionStart;
	int32_t selectionEnd = action.selectionEnd;
	if (action.confirmed)
		selectionStart = selectionEnd = 0;
	if (selectionStart < 0)
		selectionStart = 0;
	if (selectionEnd < 0)
		selectionEnd = 0;
	if (static_cast<size_t>(selectionStart) > length)
		selectionStart = static_cast<int32_t>(length);
	if (static_cast<size_t>(selectionEnd) > length)
		selectionEnd = static_cast<int32_t>(length);
	selectionStart = static_cast<int32_t>(utf8::ClampToBoundary(
		action.text, selectionStart));
	selectionEnd = static_cast<int32_t>(utf8::ClampToBoundary(
		action.text, selectionEnd));
	if (selectionStart > selectionEnd) {
		const int32_t swap = selectionStart;
		selectionStart = selectionEnd;
		selectionEnd = swap;
	}

	if (message->AddString("be:string", action.text.c_str()) != B_OK
		|| message->AddBool("be:confirmed", action.confirmed) != B_OK
		|| message->AddInt32("be:selection", selectionStart) != B_OK
		|| message->AddInt32("be:selection", selectionEnd) != B_OK) {
		delete message;
		return NULL;
	}

	int32 clauseCount = 0;
	for (size_t i = 0; i < action.clauses.size(); i++) {
		if (clauseCount >= kMaxClauses)
			break;
		int32_t start = action.clauses[i].first;
		int32_t end = action.clauses[i].second;
		if (start < 0 || end < start
			|| static_cast<size_t>(end) > length) {
			continue;
		}
		start = static_cast<int32_t>(utf8::ClampToBoundary(
			action.text, start));
		end = static_cast<int32_t>(utf8::ClampToBoundary(
			action.text, end));
		if (end < start)
			continue;
		if (message->AddInt32("be:clause_start", start) != B_OK
			|| message->AddInt32("be:clause_end", end) != B_OK) {
			delete message;
			return NULL;
		}
		clauseCount++;
	}

	if (action.confirmed) {
		/* InputServer's non-input-method-aware path only forwards a
		   confirmed change as a translated key event. Without this,
		   web/Qt controls show the bottomline but never receive the
		   committed text. BTextView ignores be:translated and handles
		   be:string as before. */
		BMessage* translated = _CreateCommitKey(action.text);
		if (translated == NULL
			|| message->AddMessage("be:translated", translated) != B_OK) {
			delete translated;
			delete message;
			return NULL;
		}
		delete translated;
	}
	if ((action.confirmed || action.inlineOnly)
		&& message->AddBool("be:inline_only", true) != B_OK) {
		delete message;
		return NULL;
	}
	return message;
}


BMessage*
CreateStopped(bool inlineOnly)
{
	BMessage* message = _CreateEvent(B_INPUT_METHOD_STOPPED);
	if (message == NULL)
		return NULL;
	if (inlineOnly
		&& message->AddBool("be:inline_only", true) != B_OK) {
		delete message;
		return NULL;
	}
	return message;
}


BMessage*
CreateLocationRequest()
{
	return _CreateEvent(B_INPUT_METHOD_LOCATION_REQUEST);
}


bool
ParseKeyMessage(const BMessage& message, bool* isKeyDown,
	HaikuKeyInput* input)
{
	if (isKeyDown == NULL || input == NULL)
		return false;
	if (message.what != B_KEY_DOWN && message.what != B_KEY_UP)
		return false;

	bool keyDown = message.what == B_KEY_DOWN;

	int32 modifiers;
	if (message.FindInt32("modifiers", &modifiers) != B_OK
		|| modifiers < 0) {
		return false;
	}

	HaikuKeyInput parsed;
	parsed.modifiers = static_cast<uint32_t>(modifiers);
	parsed.isKeyDown = keyDown;

	int32 key;
	if (message.FindInt32("key", &key) == B_OK) {
		if (key < 0 || key > 0xffff)
			return false;
		parsed.key = static_cast<uint32_t>(key);
		parsed.hasKey = true;
	}

	int32 rawChar;
	if (message.FindInt32("raw_char", &rawChar) == B_OK) {
		if (rawChar < 0 || rawChar > 0x10ffff)
			return false;
		parsed.rawChar = static_cast<uint32_t>(rawChar);
		parsed.hasRawChar = true;
	}

	const char* bytes = NULL;
	if (message.FindString("bytes", &bytes) == B_OK && bytes != NULL) {
		const size_t length = strlen(bytes);
		if (length > kMaxKeyBytes)
			return false;
		parsed.bytes.assign(bytes, length);
		parsed.hasBytes = true;
	}

	int32 repeat;
	if (message.FindInt32("be:key_repeat", &repeat) == B_OK && repeat > 1)
		parsed.isRepeat = true;

	*isKeyDown = keyDown;
	*input = parsed;
	return true;
}


bool
ParseLocationReply(const BMessage& message,
	std::vector<BPoint>* points, std::vector<float>* heights)
{
	if (points == NULL || heights == NULL)
		return false;

	BPoint point;
	float height;
	int32 count = 0;
	while (message.FindPoint("be:location_reply", count, &point) == B_OK) {
		if (count >= static_cast<int32>(kMaxLocationPoints))
			return false;
		points->push_back(point);
		count++;
	}
	if (count == 0)
		return false;

	count = 0;
	while (message.FindFloat("be:height_reply", count, &height) == B_OK) {
		if (count >= static_cast<int32>(kMaxLocationPoints))
			return false;
		heights->push_back(height);
		count++;
	}

	if (points->size() != heights->size())
		return false;

	for (size_t i = 0; i < points->size(); i++) {
		if (!isfinite((*points)[i].x) || !isfinite((*points)[i].y)
			|| !isfinite((*heights)[i]) || (*heights)[i] < 0
			|| (*heights)[i] > 1000
			|| fabsf((*points)[i].x) > 100000
			|| fabsf((*points)[i].y) > 100000) {
			return false;
		}
	}
	return true;
}


} // namespace haiku
} // namespace haikurime

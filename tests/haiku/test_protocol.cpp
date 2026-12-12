/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * This test is built and run on Haiku only. It verifies the protocol
 * field names against the public headers and the builder/parser logic.
 */
#include "TestHarness.h"

#include <AppDefs.h>
#include <Handler.h>
#include <Input.h>
#include <InterfaceDefs.h>
#include <Looper.h>
#include <Message.h>

#include <math.h>

#include "../src/platform/haiku/KeyMapper.h"
#include "../src/platform/haiku/Protocol.h"


using namespace haikurime;
using namespace haikurime::haiku;


static_assert(modifier::kShift == B_SHIFT_KEY, "Shift mask drift");
static_assert(modifier::kCommand == B_COMMAND_KEY, "Command mask drift");
static_assert(modifier::kControl == B_CONTROL_KEY, "Control mask drift");
static_assert(modifier::kCapsLock == B_CAPS_LOCK, "Caps mask drift");
static_assert(modifier::kOption == B_OPTION_KEY, "Option mask drift");
static_assert(modifier::kNumLock == B_NUM_LOCK, "Num mask drift");
static_assert(modifier::kLeftShift == B_LEFT_SHIFT_KEY, "left shift drift");
static_assert(modifier::kRightOption == B_RIGHT_OPTION_KEY,
	"right option drift");

static_assert(B_INPUT_METHOD_STARTED == 0, "opcode drift");
static_assert(B_INPUT_METHOD_STOPPED == 1, "opcode drift");
static_assert(B_INPUT_METHOD_CHANGED == 2, "opcode drift");
static_assert(B_INPUT_METHOD_LOCATION_REQUEST == 3, "opcode drift");


namespace {


int32
FindOpcode(const BMessage& message)
{
	int32 opcode = -1;
	if (message.FindInt32("be:opcode", &opcode) != B_OK)
		return -1;
	return opcode;
}


Action
MakeChangedAction(const std::string& text)
{
	Action action;
	action.type = ActionType::kChanged;
	action.text = text;
	action.cursor = static_cast<int32_t>(text.size());
	return action;
}


} // namespace


HAR_TEST(ProtocolStartedRequiresValidMessenger)
{
	BMessage* message = CreateStarted(BMessenger());
	HAR_CHECK(message == NULL);

	BLooper* looper = new BLooper("ProtocolTest");
	BHandler* handler = new BHandler("handler");
	looper->AddHandler(handler);
	looper->Run();

	BMessenger messenger(handler);
	HAR_CHECK(messenger.IsValid());
	message = CreateStarted(messenger, true);
	HAR_CHECK(message != NULL);
	if (message != NULL) {
		HAR_CHECK_EQ(static_cast<int32>(B_INPUT_METHOD_STARTED),
			FindOpcode(*message));
		BMessenger replyTo;
		HAR_CHECK(message->FindMessenger("be:reply_to", &replyTo) == B_OK);
		HAR_CHECK(replyTo == messenger);
		bool inlineOnly = false;
		HAR_CHECK(message->FindBool("be:inline_only", &inlineOnly) == B_OK);
		HAR_CHECK(inlineOnly);
		delete message;
	}

	looper->Lock();
	looper->Quit();
}


HAR_TEST(ProtocolChangedFields)
{
	Action action = MakeChangedAction("ni");
	action.selectionStart = 0;
	action.selectionEnd = 1;
	action.clauses.push_back(std::make_pair(0, 1));
	action.clauses.push_back(std::make_pair(1, 2));

	BMessage* message = CreateChanged(action);
	HAR_CHECK(message != NULL);
	if (message != NULL) {
		HAR_CHECK_EQ(static_cast<int32>(B_INPUT_METHOD_CHANGED),
			FindOpcode(*message));
		const char* text = NULL;
		HAR_CHECK(message->FindString("be:string", &text) == B_OK);
		HAR_CHECK(text != NULL);
		if (text != NULL)
			HAR_CHECK_EQ(std::string("ni"), std::string(text));

		bool confirmed = true;
		HAR_CHECK(message->FindBool("be:confirmed", &confirmed) == B_OK);
		HAR_CHECK(!confirmed);

		int32 selectionStart = -1;
		int32 selectionEnd = -1;
		HAR_CHECK(message->FindInt32("be:selection", 0, &selectionStart)
			== B_OK);
		HAR_CHECK(message->FindInt32("be:selection", 1, &selectionEnd)
			== B_OK);
		HAR_CHECK_EQ(0, selectionStart);
		HAR_CHECK_EQ(1, selectionEnd);

		int32 clauseStart = -1;
		int32 clauseEnd = -1;
		HAR_CHECK(message->FindInt32("be:clause_start", 1, &clauseStart)
			== B_OK);
		HAR_CHECK(message->FindInt32("be:clause_end", 1, &clauseEnd)
			== B_OK);
		HAR_CHECK_EQ(1, clauseStart);
		HAR_CHECK_EQ(2, clauseEnd);
		delete message;
	}

	/* Empty preedit is a valid CHANGED (clears the inline text). */
	action = MakeChangedAction("");
	message = CreateChanged(action);
	HAR_CHECK(message != NULL);
	if (message != NULL) {
		const char* text = NULL;
		HAR_CHECK(message->FindString("be:string", &text) == B_OK);
		HAR_CHECK(text != NULL && text[0] == '\0');
		delete message;
	}

	/* Invalid UTF-8 must never reach the focused control. */
	action = MakeChangedAction("\xff");
	HAR_CHECK(CreateChanged(action) == NULL);
}


HAR_TEST(ProtocolConfirmedCommit)
{
	Action action = MakeChangedAction("你好");
	action.confirmed = true;
	action.selectionStart = 99;
	action.selectionEnd = 99;

	BMessage* message = CreateChanged(action);
	HAR_CHECK(message != NULL);
	if (message != NULL) {
		bool confirmed = false;
		HAR_CHECK(message->FindBool("be:confirmed", &confirmed) == B_OK);
		HAR_CHECK(confirmed);

		int32 selectionStart = -1;
		int32 selectionEnd = -1;
		HAR_CHECK(message->FindInt32("be:selection", 0, &selectionStart)
			== B_OK);
		HAR_CHECK(message->FindInt32("be:selection", 1, &selectionEnd)
			== B_OK);
		HAR_CHECK_EQ(0, selectionStart);
		HAR_CHECK_EQ(0, selectionEnd);
		delete message;
	}
}


HAR_TEST(ProtocolStoppedAndLocationRequest)
{
	BMessage* message = CreateStopped(true);
	HAR_CHECK(message != NULL);
	if (message != NULL) {
		HAR_CHECK_EQ(static_cast<int32>(B_INPUT_METHOD_STOPPED),
			FindOpcode(*message));
		bool inlineOnly = false;
		HAR_CHECK(message->FindBool("be:inline_only", &inlineOnly) == B_OK);
		HAR_CHECK(inlineOnly);
		delete message;
	}

	message = CreateLocationRequest();
	HAR_CHECK(message != NULL);
	if (message != NULL) {
		HAR_CHECK_EQ(static_cast<int32>(B_INPUT_METHOD_LOCATION_REQUEST),
			FindOpcode(*message));
		delete message;
	}
}


HAR_TEST(ProtocolParseKeyMessage)
{
	BMessage message(B_KEY_DOWN);
	HAR_CHECK(message.AddInt32("modifiers", B_SHIFT_KEY) == B_OK);
	HAR_CHECK(message.AddInt32("key", 0x04) == B_OK);
	HAR_CHECK(message.AddInt32("raw_char", 'a') == B_OK);
	HAR_CHECK(message.AddString("bytes", "A") == B_OK);
	HAR_CHECK(message.AddInt32("be:key_repeat", 3) == B_OK);

	bool keyDown = false;
	HaikuKeyInput input;
	HAR_CHECK(ParseKeyMessage(message, &keyDown, &input));
	HAR_CHECK(keyDown);
	HAR_CHECK(input.hasKey);
	HAR_CHECK_EQ(0x04u, input.key);
	HAR_CHECK(input.hasRawChar);
	HAR_CHECK_EQ(static_cast<uint32_t>('a'), input.rawChar);
	HAR_CHECK_EQ(static_cast<uint32_t>(B_SHIFT_KEY), input.modifiers);
	HAR_CHECK_EQ(std::string("A"), input.bytes);
	HAR_CHECK(input.isRepeat);

	message.what = B_KEY_UP;
	HAR_CHECK(ParseKeyMessage(message, &keyDown, &input));
	HAR_CHECK(!keyDown);

	/* Missing modifiers: pass through. */
	BMessage missing(B_KEY_DOWN);
	HAR_CHECK(missing.AddInt32("key", 0x04) == B_OK);
	HAR_CHECK(!ParseKeyMessage(missing, &keyDown, &input));

	/* Wrong type for modifiers: pass through. */
	BMessage wrong(B_KEY_DOWN);
	HAR_CHECK(wrong.AddString("modifiers", "shift") == B_OK);
	HAR_CHECK(!ParseKeyMessage(wrong, &keyDown, &input));

	/* Out of range key. */
	BMessage range(B_KEY_DOWN);
	HAR_CHECK(range.AddInt32("modifiers", 0) == B_OK);
	HAR_CHECK(range.AddInt32("key", -1) == B_OK);
	HAR_CHECK(!ParseKeyMessage(range, &keyDown, &input));

	/* Not a key message. */
	BMessage other(B_MOUSE_DOWN);
	HAR_CHECK(!ParseKeyMessage(other, &keyDown, &input));
}


HAR_TEST(ProtocolParseLocationReply)
{
	BMessage message(B_INPUT_METHOD_EVENT);
	HAR_CHECK(message.AddInt32("be:opcode",
		B_INPUT_METHOD_LOCATION_REQUEST) == B_OK);
	HAR_CHECK(message.AddPoint("be:location_reply", BPoint(10, 20)) == B_OK);
	HAR_CHECK(message.AddFloat("be:height_reply", 12.0f) == B_OK);
	HAR_CHECK(message.AddPoint("be:location_reply", BPoint(18, 20)) == B_OK);
	HAR_CHECK(message.AddFloat("be:height_reply", 12.0f) == B_OK);

	std::vector<BPoint> points;
	std::vector<float> heights;
	HAR_CHECK(ParseLocationReply(message, &points, &heights));
	HAR_CHECK_EQ(2u, points.size());
	HAR_CHECK_EQ(2u, heights.size());
	HAR_CHECK_EQ(10.0f, points[0].x);

	BMessage mismatched(B_INPUT_METHOD_EVENT);
	HAR_CHECK(mismatched.AddPoint("be:location_reply", BPoint(1, 1))
		== B_OK);
	points.clear();
	heights.clear();
	HAR_CHECK(!ParseLocationReply(mismatched, &points, &heights));

	BMessage invalid(B_INPUT_METHOD_EVENT);
	HAR_CHECK(invalid.AddPoint("be:location_reply",
		BPoint(NAN, 1)) == B_OK);
	HAR_CHECK(invalid.AddFloat("be:height_reply", 1.0f) == B_OK);
	points.clear();
	heights.clear();
	HAR_CHECK(!ParseLocationReply(invalid, &points, &heights));
}

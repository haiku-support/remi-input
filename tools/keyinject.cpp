/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Development-only synthetic key injector. Sends B_KEY_DOWN/UP messages to
 * input_server so the method pipeline can be exercised without a physical
 * keyboard. Never part of the installed product.
 */
#include <Application.h>
#include <AppDefs.h>
#include <Message.h>
#include <Messenger.h>
#include <OS.h>

#include <cstdio>
#include <cstring>


namespace {


struct Key {
	uint32 hid;
	char character;
};


void
SendKey(BMessenger& target, const Key& key, bool down)
{
	BMessage message(down ? B_KEY_DOWN : B_KEY_UP);
	message.AddInt64("when", system_time());
	message.AddInt32("key", key.hid);
	message.AddInt32("modifiers", 0);
	uint8 states[16] = {};
	message.AddData("states", B_UINT8_TYPE, states, sizeof(states));
	char bytes[2] = { key.character, 0 };
	if (down) {
		message.AddInt8("byte", static_cast<int8>(key.character));
		message.AddData("bytes", B_STRING_TYPE, bytes, sizeof(bytes));
		message.AddInt32("raw_char",
			static_cast<uint32>(static_cast<uint8>(key.character) & 0x7f));
	}
	status_t status = target.SendMessage(&message);
	if (status != B_OK)
		fprintf(stderr, "send failed: %s\n", strerror(status));
	snooze(50000);
}


} // namespace


int
main(int argc, char** argv)
{
	BApplication application("application/x-vnd.HaikuRime-keyinject");
	BMessenger target("application/x-vnd.Be-input_server");
	if (!target.IsValid()) {
		fprintf(stderr, "input_server messenger invalid\n");
		return 1;
	}

	const char* text = argc >= 2 ? argv[1] : "abc";
	for (const char* p = text; *p != '\0'; p++) {
		Key key;
		key.character = *p;
		key.hid = 0x04 + (*p - 'a');
		if (*p < 'a' || *p > 'z')
			key.hid = static_cast<uint32>(*p);
		SendKey(target, key, true);
		SendKey(target, key, false);
	}
	return 0;
}

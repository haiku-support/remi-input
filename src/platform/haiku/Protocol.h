/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_PLATFORM_HAIKU_PROTOCOL_H
#define HAIKURIME_PLATFORM_HAIKU_PROTOCOL_H


#include <Messenger.h>
#include <Message.h>
#include <Point.h>

#include <vector>

#include "Composition.h"
#include "KeyMapper.h"


namespace haikurime {
namespace haiku {


/*! Builds B_INPUT_METHOD_EVENT messages for the Haiku inline composition
	protocol. Every function returns a newly allocated message (ownership
	passes to the caller / EnqueueMessage) or NULL on invalid input.

	Field names and semantics were verified against
	haiku/src/kits/interface/TextView.cpp and
	haiku/src/servers/input/InputServer.cpp at the revision recorded in
	docs/dependencies.lock.
*/
BMessage* CreateStarted(const BMessenger& replyTo, bool inlineOnly = false);
BMessage* CreateChanged(const Action& action);
BMessage* CreateStopped(bool inlineOnly = false);
BMessage* CreateLocationRequest();


/*! Extracts the public B_KEY_DOWN / B_KEY_UP fields. Returns false for
	messages that are not key events or that carry out-of-range values.
	The method must pass such messages through untouched.
*/
bool ParseKeyMessage(const BMessage& message, bool* isKeyDown,
	HaikuKeyInput* input);

/*! Parses the client's answer to LOCATION_REQUEST. Points and heights must
	come in pairs; non-finite or absurd values are rejected. The result is
	only meaningful while the current transaction is still alive.
*/
bool ParseLocationReply(const BMessage& message,
	std::vector<BPoint>* points, std::vector<float>* heights);


} // namespace haiku
} // namespace haikurime


#endif // HAIKURIME_PLATFORM_HAIKU_PROTOCOL_H

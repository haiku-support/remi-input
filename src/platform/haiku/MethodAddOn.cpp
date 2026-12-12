/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * RimeMethod.so: thin native input_server method add-on.
 *
 * The add-on contains no Rime engine and no Lua. It maps Haiku key messages
 * to the Rime key protocol, performs one bounded IPC request per key and
 * translates the engine's result into native B_INPUT_METHOD_EVENT messages.
 */
#include <InputServerMethod.h>

#include <AppDefs.h>
#include <Application.h>
#include <Catalog.h>
#include <Handler.h>
#include <Input.h>
#include <InterfaceDefs.h>
#include <Looper.h>
#include <Menu.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <Roster.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdlib>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "../../common/Types.h"
#include "../../common/Wire.h"
#include "../../ipc/EngineClient.h"
#include "../haiku/Composition.h"
#include "../haiku/KeyMapper.h"
#include "../haiku/LocalTransport.h"
#include "../haiku/Protocol.h"


namespace {


/* 16x16 B_CMAP8 icon: white "R" on black, deliberately distinct from BeCJK. */
static const uchar kRimeIcon[16 * 16] = {
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xff,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x17,0x17,0x17,0x17,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
};


static void
LogKey(const char* format, ...)
{
	int fd = open("/boot/home/workspace/project/sofware/input/build/rime-keys.log",
		O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd < 0)
		return;
	char buffer[256];
	va_list args;
	va_start(args, format);
	int length = vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	if (length > 0)
		write(fd, buffer, std::min(static_cast<size_t>(length),
			sizeof(buffer) - 1));
	close(fd);
}


#define B_TRANSLATION_CONTEXT "RimeMethod"

const uint32 kMsgOpenPreferences = 'HRPF';


class RimeMethod;


class MethodReplyHandler : public BHandler {
public:
	explicit MethodReplyHandler(RimeMethod* method)
		:
		BHandler("RimeMethodReply"),
		fMethod(method)
	{
	}

	void MessageReceived(BMessage* message) override;

private:
	RimeMethod*	fMethod;
};


class RimeMethod : public BInputServerMethod {
public:
	RimeMethod();
	virtual ~RimeMethod();

	status_t InitCheck() override;
	filter_result Filter(BMessage* message, BList* outList) override;
	status_t MethodActivated(bool active) override;

	/* Called by the reply handler (reply looper thread). */
	void ClientStopped();
	void SetLocations(const std::vector<BPoint>& points,
		const std::vector<float>& heights);

	/* Called by the reply handler for menu items. */
	void OpenPreferences();

private:
	friend class MethodReplyHandler;

	void _StartConnectionThread();
	void _StopConnectionThread();
	void _ConnectionLoop();
	void _PublishEngineState(bool ready, uint64_t generation);
	void _HandleEngineFailure(haikurime::Error error);
	void _LoadKeymap();
	void _ClearHeldKeys();
	void _TrackHeldKey(uint32_t keysym);
	bool _ReleaseHeldKey(uint32_t keysym);
	bool _EnqueueActions(const std::vector<haikurime::haiku::Action>& actions);
	void _AbortTransaction();
	haikurime::Error _SendKey(const haikurime::KeyEvent& key,
		uint64_t generation, haikurime::EngineResult* result);

	haikurime::haiku::LocalTransport	fTransport;
	haikurime::haiku::CompositionManager	fComposition;
	haikurime::haiku::KeymapInfo			fKeymap;
	bool					fHasKeymap;

	std::atomic<bool>		fActive;
	std::atomic<bool>		fStopThread;
	std::atomic<bool>		fEngineReady;
	std::atomic<bool>		fEngineLost;
	std::atomic<bool>		fClientStopped;
	std::atomic<uint64_t>	fEngineGeneration;
	std::atomic<uint64_t>	fSessionToken;
	std::atomic<uint64_t>	fMethodGeneration;

	std::thread				fConnectionThread;
	BLooper*				fReplyLooper;
	MethodReplyHandler*		fReplyHandler;
	BMessenger				fReplyMessenger;

	std::mutex				fLocationLock;
	std::vector<BPoint>		fLastLocations;
	std::vector<float>		fLastHeights;

	uint32_t				fSequence;
	uint32_t				fHeldKeys[32];
	uint8_t					fHeldCounts[32];
};


void
MethodReplyHandler::MessageReceived(BMessage* message)
{
	if (message == NULL)
		return;

	if (message->what == B_INPUT_METHOD_EVENT) {
		int32 opcode;
		if (message->FindInt32("be:opcode", &opcode) == B_OK) {
			if (opcode == B_INPUT_METHOD_STOPPED) {
				fMethod->ClientStopped();
			} else if (opcode == B_INPUT_METHOD_LOCATION_REQUEST) {
				std::vector<BPoint> points;
				std::vector<float> heights;
				if (haikurime::haiku::ParseLocationReply(*message, &points,
						&heights)) {
					fMethod->SetLocations(points, heights);
				}
			}
		}
		return;
	}

	if (message->what == kMsgOpenPreferences) {
		fMethod->OpenPreferences();
		return;
	}

	BHandler::MessageReceived(message);
}


RimeMethod::RimeMethod()
	:
	BInputServerMethod("Rime", kRimeIcon),
	fComposition(),
	fActive(false),
	fStopThread(false),
	fEngineReady(false),
	fEngineLost(false),
	fClientStopped(false),
	fEngineGeneration(0),
	fSessionToken(0),
	fMethodGeneration(0),
	fConnectionThread(),
	fReplyLooper(NULL),
	fReplyHandler(NULL),
	fReplyMessenger(),
	fSequence(0)
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		fHeldKeys[i] = 0;
		fHeldCounts[i] = 0;
	}
}


RimeMethod::~RimeMethod()
{
	MethodActivated(false);
}


status_t
RimeMethod::InitCheck()
{
	/* Constructing the add-on must not deploy dictionaries, load Lua or
	   block on the engine service. */
	return B_OK;
}


status_t
RimeMethod::MethodActivated(bool active)
{
	if (!active) {
		if (!fActive.exchange(false))
			return B_OK;
		LogKey("deactivated\n");

		_StopConnectionThread();

		const uint64_t generation = fEngineGeneration.load();
		const uint64_t session = fSessionToken.load();
		if (generation != 0 && session != 0) {
			haikurime::EngineClient client(fTransport);
			client.Adopt(generation, true);
			client.Deactivate(fMethodGeneration.load(), session, 200000);
		}

		_EnqueueActions(fComposition.Deactivate());
		_ClearHeldKeys();

		if (fReplyLooper != NULL) {
			fReplyLooper->Lock();
			fReplyLooper->Quit();
			fReplyLooper = NULL;
			fReplyHandler = NULL;
		}
		fReplyMessenger = BMessenger();
		fEngineReady = false;
		fEngineGeneration = 0;
		fSessionToken = 0;
		fClientStopped = false;
		fEngineLost = false;
		return B_OK;
	}

	if (fActive.exchange(true))
		return B_OK;
	LogKey("activated\n");

	fEngineLost = false;
	fClientStopped = false;
	fSessionToken = 0;
	fEngineReady = false;
	fEngineGeneration = 0;
	_LoadKeymap();
	fComposition.EngineReady(0);
	fComposition.Activate();
	fMethodGeneration++;

	fReplyLooper = new(std::nothrow) BLooper("RimeMethodReply");
	if (fReplyLooper == NULL) {
		fActive = false;
		return B_NO_MEMORY;
	}
	fReplyHandler = new(std::nothrow) MethodReplyHandler(this);
	if (fReplyHandler == NULL) {
		delete fReplyLooper;
		fReplyLooper = NULL;
		fActive = false;
		return B_NO_MEMORY;
	}
	fReplyLooper->AddHandler(fReplyHandler);
	fReplyLooper->Run();
	fReplyMessenger = BMessenger(fReplyHandler);

	/* Menu setup is disabled until the archived BMenu validates in the
	   Deskbar replicant; the method itself remains selectable. */
	_StartConnectionThread();
	return B_OK;
}


void
RimeMethod::_StartConnectionThread()
{
	fStopThread = false;
	try {
		fConnectionThread = std::thread([this] { _ConnectionLoop(); });
	} catch (...) {
		fEngineReady = false;
	}
}


void
RimeMethod::_StopConnectionThread()
{
	fStopThread = true;
	if (fConnectionThread.joinable())
		fConnectionThread.join();
}


void
RimeMethod::_ConnectionLoop()
{
	try {
		int64_t backoff = 1000000;	/* 1 s */
		bool activated = false;
		uint64_t activeGeneration = 0;
		while (!fStopThread.load()) {
			if (!fTransport.IsEngineRunning()) {
				status_t status = fTransport.EnsureEngineRunning();
				if (status != B_OK) {
					_PublishEngineState(false, 0);
					backoff *= 2;
					if (backoff > 30000000)
						backoff = 30000000;
					for (int64_t slept = 0;
							slept < backoff && !fStopThread.load();
							slept += 100000) {
						usleep(100000);
					}
					continue;
				}
			}

			haikurime::EngineClient client(fTransport);
			bool ready = false;
			uint64_t generation = 0;
			std::string version;
			haikurime::Error error = client.Hello(&ready, &generation,
				&version, 500000);

			if (error == haikurime::Error::kOk
				|| error == haikurime::Error::kUnavailable) {
				_PublishEngineState(ready, generation);
				backoff = 1000000;
				if (ready) {
					if (!activated || generation != activeGeneration) {
						/* Activate exactly once per engine generation;
						   re-activating every second would destroy the
						   live Rime session (and its composition). */
						uint64_t session = 0;
						error = client.Activate(fMethodGeneration.load(),
							&session, 1000000);
						if (error == haikurime::Error::kOk) {
							fSessionToken = session;
							activeGeneration = generation;
							activated = true;
						} else {
							fSessionToken = 0;
							fEngineReady = false;
							activated = false;
						}
					} else {
						uint64_t currentGeneration = 0;
						error = client.Ping(&currentGeneration, 1000000);
						if (error != haikurime::Error::kOk
							|| currentGeneration != activeGeneration) {
							fEngineReady = false;
							fSessionToken = 0;
							activated = false;
						}
					}
				} else {
					fSessionToken = 0;
					activated = false;
				}
			} else {
				_PublishEngineState(false, 0);
				fSessionToken = 0;
				backoff *= 2;
				if (backoff > 30000000)
					backoff = 30000000;
				for (int64_t slept = 0;
						slept < backoff && !fStopThread.load();
						slept += 100000) {
					usleep(100000);
				}
				continue;
			}

			/* Idle poll: detects a dead or restarted service without
			   blocking the key path. */
			for (int i = 0; i < 10 && !fStopThread.load(); i++)
				usleep(100000);
		}
	} catch (...) {
		fEngineReady = false;
		fSessionToken = 0;
	}
}


void
RimeMethod::_PublishEngineState(bool ready, uint64_t generation)
{
	const uint64_t previous = fEngineGeneration.exchange(generation);
	if (previous != 0 && previous != generation)
		fEngineLost = true;
	fEngineReady = ready && generation != 0;
	if (!fEngineReady)
		fEngineLost = true;
}


void
RimeMethod::ClientStopped()
{
	const uint64_t generation = fEngineGeneration.load();
	const uint64_t session = fSessionToken.load();
	if (generation != 0 && session != 0) {
		haikurime::EngineClient client(fTransport);
		client.Adopt(generation, true);
		client.CancelComposition(session, 20000);
	}
	fClientStopped = true;
}


void
RimeMethod::SetLocations(const std::vector<BPoint>& points,
	const std::vector<float>& heights)
{
	if (points.empty() || heights.empty())
		return;
	const uint64_t generation = fEngineGeneration.load();
	if (generation == 0)
		return;

	haikurime::wire::Anchor anchor;
	anchor.x = points[0].x;
	anchor.y = points[0].y;
	anchor.height = heights[0];

	haikurime::EngineClient client(fTransport);
	client.Adopt(generation, true);
	client.SetAnchor(anchor, 20000);

	std::lock_guard<std::mutex> lock(fLocationLock);
	fLastLocations = points;
	fLastHeights = heights;
}


void
RimeMethod::OpenPreferences()
{
	be_roster->Launch(haikurime::haiku::LocalTransport::kPreferencesSignature);
}


haikurime::Error
RimeMethod::_SendKey(const haikurime::KeyEvent& key, uint64_t generation,
	haikurime::EngineResult* result)
{
	haikurime::EngineClient client(fTransport);
	client.Adopt(generation, true);
	return client.ProcessKey(fMethodGeneration.load(), fSessionToken.load(),
		++fSequence, key, result, haikurime::limits::kKeyTimeoutMicros);
}


filter_result
RimeMethod::Filter(BMessage* message, BList* outList)
{
	(void)outList;
	try {
		if (!fActive.load() || message == NULL)
			return B_DISPATCH_MESSAGE;

		bool isKeyDown = true;
		haikurime::haiku::HaikuKeyInput input;
		if (!haikurime::haiku::ParseKeyMessage(*message, &isKeyDown, &input))
			return B_DISPATCH_MESSAGE;
		LogKey("raw key=%u raw=%u mods=0x%x bytes=%zu down=%d\n",
			input.key, input.rawChar, input.modifiers, input.bytes.size(),
			isKeyDown ? 1 : 0);

		if (fClientStopped.exchange(false)) {
			fComposition.ClientStopped();
			_ClearHeldKeys();
		}
		if (fEngineLost.exchange(false)) {
			_EnqueueActions(fComposition.EngineLost());
			_ClearHeldKeys();
		}

		if (!fEngineReady.load() || fSessionToken.load() == 0)
			return B_DISPATCH_MESSAGE;

		const uint64_t generation = fEngineGeneration.load();
		if (fComposition.EngineGeneration() != generation)
			fComposition.EngineReady(generation);

		haikurime::haiku::KeyMapping mapping
			= haikurime::haiku::MapKey(input,
				fHasKeymap ? &fKeymap : NULL);
		LogKey("map mapped=%d sym=%u mods=0x%x modifier=%d\n",
			mapping.mapped ? 1 : 0, mapping.event.keycode,
			mapping.event.modifiers, mapping.modifier ? 1 : 0);
		if (!mapping.mapped)
			return B_DISPATCH_MESSAGE;

		/* Modifier keys are never consumed, but Rime still needs to see
		   them: Shift release toggles ascii_mode in the default schema.
		   The event is passed to the application unchanged. */
		if (mapping.modifier) {
			haikurime::EngineResult ignored;
			_SendKey(mapping.event, generation, &ignored);
			return B_DISPATCH_MESSAGE;
		}

		if (!isKeyDown) {
			/* Keep press/release pairs together for keys we consumed. */
			if (_ReleaseHeldKey(mapping.event.keycode))
				return B_SKIP_MESSAGE;
			return B_DISPATCH_MESSAGE;
		}

		haikurime::EngineResult result;
		haikurime::Error error = _SendKey(mapping.event, generation,
			&result);
		if (error != haikurime::Error::kOk) {
			_HandleEngineFailure(error);
			return B_DISPATCH_MESSAGE;
		}

		std::vector<haikurime::haiku::Action> actions
			= fComposition.ApplyEngineResult(generation, result);
		LogKey("result key=%u consumed=%d actions=%zu\n",
			mapping.event.keycode, result.consumed ? 1 : 0,
			actions.size());
		if (!_EnqueueActions(actions)) {
			_AbortTransaction();
			/* The key was consumed by the engine; inserting the raw key
			   now would duplicate or corrupt input. Drop it once. */
			return result.consumed ? B_SKIP_MESSAGE : B_DISPATCH_MESSAGE;
		}

		if (!result.consumed)
			return B_DISPATCH_MESSAGE;

		_TrackHeldKey(mapping.event.keycode);
		return B_SKIP_MESSAGE;
	} catch (...) {
		_AbortTransaction();
		return B_DISPATCH_MESSAGE;
	}
}


void
RimeMethod::_HandleEngineFailure(haikurime::Error error)
{
	if (error == haikurime::Error::kUnavailable)
		fEngineReady = false;

	/* Any failure is ambiguous: the engine may or may not have changed
	   its state. Cancel the visible composition, do not retry the key and
	   let the *original* event through untouched. */
	_EnqueueActions(fComposition.EngineLost());
	_ClearHeldKeys();
	fClientStopped = false;
}


void
RimeMethod::_AbortTransaction()
{
	_EnqueueActions(fComposition.EngineLost());
	_ClearHeldKeys();
}


bool
RimeMethod::_EnqueueActions(
	const std::vector<haikurime::haiku::Action>& actions)
{
	for (size_t i = 0; i < actions.size(); i++) {
		const haikurime::haiku::Action& action = actions[i];
		BMessage* message = NULL;
		switch (action.type) {
			case haikurime::haiku::ActionType::kStarted:
				message = haikurime::haiku::CreateStarted(fReplyMessenger,
					action.inlineOnly);
				break;
			case haikurime::haiku::ActionType::kChanged:
				message = haikurime::haiku::CreateChanged(action);
				break;
			case haikurime::haiku::ActionType::kStopped:
				message = haikurime::haiku::CreateStopped(action.inlineOnly);
				break;
		}
		if (message == NULL) {
			debug_printf("Rime: could not build action %d\n",
				static_cast<int>(action.type));
			return false;
		}
		if (EnqueueMessage(message) != B_OK) {
			LogKey("enqueue failed action=%d\n",
				static_cast<int>(action.type));
			delete message;
			return false;
		}

		if (action.type == haikurime::haiku::ActionType::kStarted
			|| action.type == haikurime::haiku::ActionType::kChanged) {
			/* Ask the client for the caret positions of the inline text so
			   the engine-owned candidate window can follow it. */
			BMessage* request = haikurime::haiku::CreateLocationRequest();
			if (request != NULL && EnqueueMessage(request) != B_OK)
				delete request;
		}
	}
	return true;
}


void
RimeMethod::_TrackHeldKey(uint32_t keysym)
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		if (fHeldKeys[i] == keysym) {
			if (fHeldCounts[i] < 255)
				fHeldCounts[i]++;
			return;
		}
		if (fHeldKeys[i] == 0) {
			fHeldKeys[i] = keysym;
			fHeldCounts[i] = 1;
			return;
		}
	}
}


bool
RimeMethod::_ReleaseHeldKey(uint32_t keysym)
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		if (fHeldKeys[i] != keysym)
			continue;
		if (fHeldCounts[i] > 1) {
			fHeldCounts[i]--;
			return true;
		}
		fHeldKeys[i] = 0;
		fHeldCounts[i] = 0;
		return true;
	}
	return false;
}


void
RimeMethod::_LoadKeymap()
{
	key_map* map = NULL;
	char* buffer = NULL;
	get_key_map(&map, &buffer);
	if (map == NULL) {
		fHasKeymap = false;
		return;
	}
	fKeymap.leftShift = map->left_shift_key;
	fKeymap.rightShift = map->right_shift_key;
	fKeymap.leftControl = map->left_control_key;
	fKeymap.rightControl = map->right_control_key;
	fKeymap.leftOption = map->left_option_key;
	fKeymap.rightOption = map->right_option_key;
	fKeymap.leftCommand = map->left_command_key;
	fKeymap.rightCommand = map->right_command_key;
	fKeymap.capsLock = map->caps_key;
	fKeymap.numLock = map->num_key;
	fKeymap.scrollLock = map->scroll_key;
	fHasKeymap = true;
	free(map);
	free(buffer);
}


void
RimeMethod::_ClearHeldKeys()
{
	for (size_t i = 0; i < sizeof(fHeldKeys) / sizeof(fHeldKeys[0]); i++) {
		fHeldKeys[i] = 0;
		fHeldCounts[i] = 0;
	}
}


} // namespace


extern "C" BInputServerMethod*
instantiate_input_method()
{
	try {
		return new(std::nothrow) RimeMethod();
	} catch (...) {
		return NULL;
	}
}

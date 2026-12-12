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
#include <Looper.h>
#include <Menu.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <Roster.h>

#include <atomic>
#include <cstdio>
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
	void _SetupMenu();
	void _PublishEngineState(bool ready, uint64_t generation);
	void _HandleEngineFailure(haikurime::Error error);
	void _ClearHeldKeys();
	void _TrackHeldKey(uint32_t keysym);
	bool _ReleaseHeldKey(uint32_t keysym);
	bool _EnqueueActions(const std::vector<haikurime::haiku::Action>& actions);
	void _AbortTransaction();
	haikurime::Error _SendKey(const haikurime::KeyEvent& key,
		uint64_t generation, haikurime::EngineResult* result);

	haikurime::haiku::LocalTransport	fTransport;
	haikurime::haiku::CompositionManager	fComposition;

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
	BInputServerMethod("Rime", NULL),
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

		_StopConnectionThread();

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

	fEngineLost = false;
	fClientStopped = false;
	fSessionToken = 0;
	fEngineReady = false;
	fEngineGeneration = 0;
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

	_SetupMenu();
	_StartConnectionThread();
	return B_OK;
}


void
RimeMethod::_SetupMenu()
{
	BMenu* menu = new(std::nothrow) BMenu("Rime");
	if (menu == NULL)
		return;
	BMenuItem* item = new(std::nothrow) BMenuItem(
		B_TRANSLATE("Rime Settings" "\xe2\x80\xa6"),
		new BMessage(kMsgOpenPreferences));
	if (item == NULL || menu->AddItem(item) != B_OK) {
		delete item;
		delete menu;
		return;
	}
	SetMenu(menu, fReplyMessenger);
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
					uint64_t session = 0;
					error = client.Activate(fMethodGeneration.load(),
						&session, 1000000);
					if (error == haikurime::Error::kOk) {
						fSessionToken = session;
					} else {
						fSessionToken = 0;
						fEngineReady = false;
					}
				} else {
					fSessionToken = 0;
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
	fClientStopped = true;
}


void
RimeMethod::SetLocations(const std::vector<BPoint>& points,
	const std::vector<float>& heights)
{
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
			= haikurime::haiku::MapKey(input);
		if (!mapping.mapped || mapping.modifier)
			return B_DISPATCH_MESSAGE;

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
		if (message == NULL)
			return false;
		if (EnqueueMessage(message) != B_OK) {
			delete message;
			return false;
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

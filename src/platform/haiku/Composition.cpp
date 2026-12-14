/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "Composition.h"

#include <algorithm>

#include "../../common/Utf8.h"


namespace haikurime {
namespace haiku {


CompositionManager::CompositionManager()
	:
	fPhase(CompositionPhase::kInactive),
	fStarted(false),
	fInlineOnly(false),
	fTransactionToken(0),
	fEngineGeneration(0)
{
}


void
CompositionManager::Activate()
{
	_ResetTransaction();
	fSnapshot = Snapshot();
	fPhase = CompositionPhase::kIdle;
}


std::vector<Action>
CompositionManager::Deactivate()
{
	std::vector<Action> actions = _Cancel();
	fPhase = CompositionPhase::kInactive;
	fSnapshot = Snapshot();
	return actions;
}


std::vector<Action>
CompositionManager::ApplyEngineResult(uint64_t generation,
	const EngineResult& result)
{
	std::vector<Action> actions;

	if (!AcceptsGeneration(generation) || fPhase == CompositionPhase::kInactive
		|| fPhase == CompositionPhase::kRecovering) {
		return actions;
	}

	if (!result.consumed) {
		/* The engine declined the key. If a composition was still open,
		   the key must not be inserted into it: cancel first, then let
		   the method pass the original event through. */
		if (fStarted)
			return _Cancel();
		return actions;
	}

	const Composition& composition = result.snapshot.composition;

	if (result.hasCommit) {
		if (!utf8::IsValid(result.commit)
			|| result.commit.size() > limits::kMaxCommitBytes
			|| result.commit.empty()) {
			/* Never inject unvalidated bytes into the focused control. */
			return _Cancel();
		}

		if (!fStarted) {
			fTransactionToken++;
			fStarted = true;
			Action started;
			started.type = ActionType::kStarted;
			started.inlineOnly = fInlineOnly;
			actions.push_back(started);
		}

		Action changed;
		changed.type = ActionType::kChanged;
		changed.confirmed = true;
		changed.text = result.commit;
		changed.inlineOnly = true;
		changed.selectionStart = 0;
		changed.selectionEnd = 0;
		changed.cursor = static_cast<int32_t>(changed.text.size());
		actions.push_back(changed);

		actions.push_back(Action{ ActionType::kStopped, std::string(), false,
			0, 0, 0, std::vector<std::pair<int32_t, int32_t> >(),
			fInlineOnly });

		fSnapshot = result.snapshot;
		_ResetTransaction();
		fPhase = CompositionPhase::kIdle;
		return actions;
	}

	if (composition.preedit.empty()) {
		/* Nothing to display. If a preedit was visible, remove it. */
		if (fStarted)
			actions = _Cancel();
		fSnapshot = result.snapshot;
		return actions;
	}

	if (!_Validate(composition))
		return _Cancel();

	if (!fStarted) {
		fTransactionToken++;
		fStarted = true;
		fPhase = CompositionPhase::kComposing;
		Action started;
		started.type = ActionType::kStarted;
		started.inlineOnly = fInlineOnly;
		actions.push_back(started);
	}

	fSnapshot = result.snapshot;
	actions.push_back(_MakeChanged(fSnapshot.composition));
	return actions;
}


std::vector<Action>
CompositionManager::ClientStopped()
{
	/* The client already removed the inline text; do not echo STOPPED. */
	_ResetTransaction();
	fSnapshot.composition = Composition();
	if (fPhase == CompositionPhase::kComposing)
		fPhase = CompositionPhase::kIdle;
	return std::vector<Action>();
}


std::vector<Action>
CompositionManager::EngineLost()
{
	std::vector<Action> actions = _Cancel();
	fPhase = CompositionPhase::kRecovering;
	fSnapshot = Snapshot();
	return actions;
}


std::vector<Action>
CompositionManager::EngineReady(uint64_t generation)
{
	fEngineGeneration = generation;
	_ResetTransaction();
	if (fPhase == CompositionPhase::kRecovering)
		fPhase = CompositionPhase::kIdle;
	fSnapshot = Snapshot();
	return std::vector<Action>();
}


Action
CompositionManager::_MakeChanged(const Composition& composition) const
{
	Action action;
	action.type = ActionType::kChanged;
	action.confirmed = false;
	action.text = composition.preedit;
	action.cursor = composition.cursorByte;
	action.selectionStart = composition.selectionStartByte;
	action.selectionEnd = composition.selectionEndByte;
	action.inlineOnly = fInlineOnly;
	return action;
}


bool
CompositionManager::_Validate(const Composition& composition) const
{
	if (!utf8::IsValid(composition.preedit))
		return false;
	if (composition.preedit.size() > limits::kMaxPreeditBytes)
		return false;
	if (composition.cursorByte < 0
		|| composition.selectionStartByte < 0
		|| composition.selectionEndByte < 0
		|| static_cast<size_t>(composition.cursorByte) > composition.preedit.size()
		|| static_cast<size_t>(composition.selectionStartByte)
			> composition.preedit.size()
		|| static_cast<size_t>(composition.selectionEndByte)
			> composition.preedit.size())
		return false;
	if (!utf8::IsBoundary(composition.preedit,
			static_cast<size_t>(composition.cursorByte))
		|| !utf8::IsBoundary(composition.preedit,
			static_cast<size_t>(composition.selectionStartByte))
		|| !utf8::IsBoundary(composition.preedit,
			static_cast<size_t>(composition.selectionEndByte))) {
		return false;
	}
	return true;
}


std::vector<Action>
CompositionManager::_Cancel()
{
	std::vector<Action> actions;
	if (fStarted) {
		Action stopped;
		stopped.type = ActionType::kStopped;
		stopped.inlineOnly = fInlineOnly;
		actions.push_back(stopped);
	}
	_ResetTransaction();
	fSnapshot.composition = Composition();
	if (fPhase == CompositionPhase::kComposing)
		fPhase = CompositionPhase::kIdle;
	return actions;
}


void
CompositionManager::_ResetTransaction()
{
	fStarted = false;
	fSnapshot.composition = Composition();
}


} // namespace haiku
} // namespace haikurime

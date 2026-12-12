/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_PLATFORM_HAIKU_COMPOSITION_H
#define HAIKURIME_PLATFORM_HAIKU_COMPOSITION_H


#include <cstdint>
#include <utility>
#include <vector>

#include "../../common/Types.h"


namespace haikurime {
namespace haiku {


enum class CompositionPhase {
	kInactive,
	kIdle,
	kComposing,
	kRecovering,
};


enum class ActionType {
	kStarted,
	kChanged,
	kStopped,
};


/*! A protocol event that the platform layer must translate into a
	B_INPUT_METHOD_EVENT. Contains no Haiku types so the state machine can be
	tested on any platform.
*/
struct Action {
	ActionType	type = ActionType::kStopped;
	std::string	text;			/* CHANGED: UTF-8 preedit or commit */
	bool		confirmed = false;
	int32_t		selectionStart = 0;
	int32_t		selectionEnd = 0;
	int32_t		cursor = 0;
	std::vector<std::pair<int32_t, int32_t> > clauses;
	bool		inlineOnly = false;
};


/*! Owns the single active input transaction for this method generation.

	Invariants:
	- A CHANGED action is only produced after a STARTED action of the same
	  transaction, and never after that transaction's STOPPED action.
	- Every started transaction is terminated by exactly one STOPPED action,
	  either on commit, cancellation, deactivation or engine loss.
	- Commits are only accepted while the composition is active and are
	  never retried after a timeout or a generation change.
	- Offsets are byte offsets clamped to UTF-8 code point boundaries.
*/
class CompositionManager {
public:
	CompositionManager();

	void Activate();
	std::vector<Action> Deactivate();

	CompositionPhase Phase() const { return fPhase; }
	bool IsActive() const { return fPhase != CompositionPhase::kInactive; }
	bool IsComposing() const { return fStarted; }

	/*! Incremented when a new transaction starts. Late replies carrying an
		older token must be discarded. */
	uint64_t TransactionToken() const { return fTransactionToken; }

	void SetInlineOnly(bool inlineOnly) { fInlineOnly = inlineOnly; }
	bool InlineOnly() const { return fInlineOnly; }

	/*! Engine generation handling. Results from an older generation are
		rejected and never committed. */
	uint64_t EngineGeneration() const { return fEngineGeneration; }
	void SetEngineGeneration(uint64_t generation)
		{ fEngineGeneration = generation; }
	bool AcceptsGeneration(uint64_t generation) const
		{ return generation == fEngineGeneration; }

	/*! Applies one engine key result and returns the protocol actions.
		Returns no actions for a result from a stale generation. */
	std::vector<Action> ApplyEngineResult(uint64_t generation,
		const EngineResult& result);

	/*! Client sent STOPPED (focus change or cancel); the client already
		dropped the inline text, so no STOPPED is echoed. */
	std::vector<Action> ClientStopped();

	/*! Engine crashed, timed out or was torn down. Cancels any composition
		and enters the recovering state. */
	std::vector<Action> EngineLost();

	/*! Engine (re)initialised. Leaves recovering only when the engine is
		actually ready. */
	std::vector<Action> EngineReady(uint64_t generation);

	const Snapshot& LastSnapshot() const { return fSnapshot; }
	const Composition& Current() const { return fSnapshot.composition; }

private:
	void _ResetTransaction();
	std::vector<Action> _Cancel();
	Action _MakeChanged(const Composition& composition) const;
	bool _Validate(const Composition& composition) const;

	CompositionPhase	fPhase;
	bool				fStarted;
	bool				fInlineOnly;
	uint64_t			fTransactionToken;
	uint64_t			fEngineGeneration;
	Snapshot			fSnapshot;
};


} // namespace haiku
} // namespace haikurime


#endif // HAIKURIME_PLATFORM_HAIKU_COMPOSITION_H

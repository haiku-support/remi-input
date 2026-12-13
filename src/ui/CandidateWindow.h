/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_UI_CANDIDATE_WINDOW_H
#define HAIKURIME_UI_CANDIDATE_WINDOW_H


#include <Messenger.h>
#include <Point.h>
#include <Window.h>

#include <string>
#include <vector>

#include "../common/Types.h"


namespace haikurime {


class CandidateView;


/*! Non-activating native candidate window owned by the engine process.

	The engine looper sends it snapshots through a BMessenger; it never
	touches the input path and must not take focus.
*/
class CandidateWindow : public BWindow {
public:
	CandidateWindow();

	/*! Posts a snapshot to the window (asynchronous, bounded). */
	static void PostSnapshot(const BMessenger& target, const Snapshot& snapshot);

	/*! Positions the window at the caret reported by the client. Until a
		client location reply arrives, a safe bottom-right position is used. */
	static void PostAnchor(const BMessenger& target, const BPoint& point,
		float lineHeight);

	/*! Registers the add-on transaction owner for candidate clicks. */
	void SetFrontend(const BMessenger& frontend);

	void MessageReceived(BMessage* message) override;

private:
	void _ApplySnapshot(const Snapshot& snapshot);
	void _Hide();
	void _Place();

	CandidateView*	fView;
	BPoint	fAnchor;
	float	fLineHeight;
	bool	fHasAnchor;
};


} // namespace haikurime


#endif // HAIKURIME_UI_CANDIDATE_WINDOW_H

/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_PLATFORM_HAIKU_CANDIDATE_WINDOW_H
#define HAIKURIME_PLATFORM_HAIKU_CANDIDATE_WINDOW_H


#include <Messenger.h>
#include <Point.h>
#include <Window.h>

#include <string>
#include <vector>


namespace haikurime {
namespace haiku {


/*! Native, non-activating candidate window.

	The window lives in the input_server team and is only touched through
	its BMessenger; the key path never waits for the window.
*/
class CandidateWindow : public BWindow {
public:
	CandidateWindow();

	void SetCandidates(const std::vector<std::string>& texts,
		const std::vector<std::string>& labels,
		const std::vector<std::string>& comments, int32 highlighted);
	void SetAnchor(const BPoint& screenPoint, float lineHeight);
	void HideCandidates();

	void MessageReceived(BMessage* message) override;

private:
	class View;
	friend class View;

	View*	fView;
	BPoint	fAnchor;
	float	fLineHeight;
	bool	fHasAnchor;
};


} // namespace haiku
} // namespace haikurime


#endif // HAIKURIME_PLATFORM_HAIKU_CANDIDATE_WINDOW_H

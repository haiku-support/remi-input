/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "CandidateWindow.h"

#include <AppDefs.h>
#include <InterfaceDefs.h>
#include <Message.h>
#include <Messenger.h>
#include <OS.h>
#include <Screen.h>
#include <String.h>
#include <View.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "../common/Wire.h"


namespace haikurime {


static bool
_DebugEnabled()
{
	static const bool enabled = getenv("HAIKURIME_DEBUG") != NULL;
	return enabled;
}


/*! Geometry of the pre-edit line that input_server shows for views that are
	not input-method-aware (BottomlineWindow).  Haiku creates it once per
	composition at a fixed place on the main screen: 350x16 at (100, 2/3 H).
	It uses B_FLOATING_ALL_WINDOW_FEEL, so it is painted above our panel
	whenever the two overlap - and because the panel is a single row, a small
	overlap is enough to hide the leading candidates.  The rectangle is
	therefore treated as a keep-out area.  It is a property of the Haiku
	input server, not of any particular client, so deriving it here keeps the
	behaviour generic. */
static BRect
_BottomlineRect(const BRect& screenFrame)
{
	const float height = 16.0f;
	const float top = screenFrame.top + screenFrame.Height() * 2.0f / 3.0f
		- height / 2.0f;
	return BRect(screenFrame.left + 100.0f, top,
		screenFrame.left + 100.0f + 350.0f - 1.0f, top + height - 1.0f);
}


const uint32 kMsgSnapshot = 'HCUP';
const uint32 kMsgHide = 'HCHD';
const uint32 kMsgAnchor = 'HCAN';
const uint32 kMsgSelectCandidate = 'HRsc';


class CandidateView : public BView {
public:
	CandidateView()
		:
		BView(BRect(0, 0, 200, 40), "candidates", B_FOLLOW_ALL,
			B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
		fHighlighted(0)
	{
		SetViewColor(ui_color(B_MENU_BACKGROUND_COLOR));
		SetLowColor(ui_color(B_MENU_BACKGROUND_COLOR));
		SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
	}

	void SetCandidates(const std::vector<std::string>& texts,
		const std::vector<std::string>& labels,
		const std::vector<std::string>& comments, int32 highlighted,
		int32 pageNumber)
	{
		fTexts = texts;
		fLabels = labels;
		fComments = comments;
		fHighlighted = highlighted;
		fPageNumber = pageNumber;
		if (fHighlighted < 0
			|| static_cast<size_t>(fHighlighted) >= fTexts.size()) {
			fHighlighted = 0;
		}
		_ResizeToFit();
		Invalidate();
	}

	void SetFrontend(const BMessenger& frontend)
	{
		fFrontend = frontend;
	}

	void MouseDown(BPoint where) override
	{
		if (fTexts.empty() || !fFrontend.IsValid())
			return;
		int32 item = -1;
		for (size_t i = 0; i < fRects.size(); i++) {
			if (fRects[i].Contains(where)) {
				item = static_cast<int32>(i);
				break;
			}
		}
		if (_DebugEnabled()) {
			fprintf(stderr, "candidate window: click x=%.1f y=%.1f item=%d "
				"items=%zu\n", where.x, where.y, static_cast<int>(item),
				fTexts.size());
		}
		if (item < 0 || static_cast<size_t>(item) >= fTexts.size())
			return;
		fHighlighted = item;
		Invalidate();
		/* Ask the add-on (the transaction owner) to perform the actual
		   selection. The page number binds the click to the snapshot that
		   produced this list; the engine rejects a stale page. */
		BMessage message(kMsgSelectCandidate);
		if (message.AddInt32("page", fPageNumber) == B_OK
			&& message.AddInt32("index", item) == B_OK) {
			fFrontend.SendMessage(&message);
		}
	}

	void Clear()
	{
		fTexts.clear();
		fLabels.clear();
		fComments.clear();
		fHighlighted = 0;
	}

	float PreferredWidth() const { return fWidth; }
	float PreferredHeight() const { return fHeight; }

	void Draw(BRect updateRect) override
	{
		(void)updateRect;
		if (fTexts.empty())
			return;

		font_height fontMetrics;
		be_plain_font->GetHeight(&fontMetrics);
		const float baseline = fontMetrics.ascent + 3;

		for (size_t i = 0; i < fTexts.size() && i < fRects.size(); i++) {
			const BRect row = fRects[i];
			if (static_cast<int32>(i) == fHighlighted) {
				SetLowColor(ui_color(B_MENU_SELECTED_BACKGROUND_COLOR));
				SetHighColor(ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR));
				FillRect(row, B_SOLID_LOW);
			} else {
				SetLowColor(ui_color(B_MENU_BACKGROUND_COLOR));
				SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
			}

			float x = row.left + 6;
			if (i < fLabels.size() && !fLabels[i].empty()) {
				SetHighColor(static_cast<int32>(i) == fHighlighted
					? ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR)
					: ui_color(B_MENU_ITEM_TEXT_COLOR));
				DrawString(fLabels[i].c_str(), BPoint(x, baseline));
				x += StringWidth(fLabels[i].c_str()) + 6;
			}
			SetHighColor(static_cast<int32>(i) == fHighlighted
				? ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR)
				: ui_color(B_MENU_ITEM_TEXT_COLOR));
			DrawString(fTexts[i].c_str(), BPoint(x, baseline));
			x += StringWidth(fTexts[i].c_str()) + 8;

			if (i < fComments.size() && !fComments[i].empty()) {
				SetHighColor(static_cast<int32>(i) == fHighlighted
					? ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR)
					: ui_color(B_MENU_ITEM_TEXT_COLOR));
				DrawString(fComments[i].c_str(), BPoint(x, baseline));
			}
		}

		SetLowColor(ui_color(B_MENU_BACKGROUND_COLOR));
		SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
	}

private:
	float _RowHeight() const
	{
		font_height fontMetrics;
		be_plain_font->GetHeight(&fontMetrics);
		return ceilf(fontMetrics.ascent + fontMetrics.descent
			+ fontMetrics.leading) + 4;
	}

	void _ResizeToFit()
	{
		font_height fontMetrics;
		be_plain_font->GetHeight(&fontMetrics);
		const float rowHeight = _RowHeight();
		fRects.clear();
		float x = 0;
		for (size_t i = 0; i < fTexts.size(); i++) {
			float itemWidth = 12;
			if (i < fLabels.size())
				itemWidth += StringWidth(fLabels[i].c_str()) + 6;
			itemWidth += StringWidth(fTexts[i].c_str());
			if (i < fComments.size() && !fComments[i].empty())
				itemWidth += StringWidth(fComments[i].c_str()) + 8;
			fRects.push_back(BRect(x, 0, x + itemWidth - 1,
				rowHeight - 1));
			x += itemWidth;
		}
		fWidth = std::max(20.0f, x + 4);
		fHeight = rowHeight;
	}

	std::vector<std::string>	fTexts;
	std::vector<std::string>	fLabels;
	std::vector<std::string>	fComments;
	std::vector<BRect>		fRects;
	int32						fHighlighted;
	int32						fPageNumber = 0;
	BMessenger					fFrontend;
	float						fWidth = 200;
	float						fHeight = 40;
};


CandidateWindow::CandidateWindow()
	:
	BWindow(BRect(0, 0, 200, 40), "",
		B_NO_BORDER_WINDOW_LOOK, B_FLOATING_ALL_WINDOW_FEEL,
		B_AVOID_FOCUS | B_NOT_CLOSABLE | B_NOT_ZOOMABLE | B_NOT_MINIMIZABLE
			| B_NOT_RESIZABLE | B_WILL_ACCEPT_FIRST_CLICK
			| B_ASYNCHRONOUS_CONTROLS, B_ALL_WORKSPACES),
	fAnchor(),
	fLineHeight(16),
	fHasAnchor(false)
{
	/* No title tab: the candidate panel must not paint a separate "Rime"
	   strip above the Bottomline. */
	fView = new(std::nothrow) CandidateView();
	if (fView != NULL)
		AddChild(fView);
	/* A newly constructed BWindow is hidden; do not call Hide() here.
	   Hiding before Run() left the window in a state where later Show()
	   reported success but never mapped it. */
	Run();
}


void
CandidateWindow::PostSnapshot(const BMessenger& target, const Snapshot& snapshot)
{
	wire::Writer writer;
	Error error = wire::EncodeSnapshot(snapshot, writer);
	if (error != Error::kOk) {
		fprintf(stderr, "candidate window: encode failed: %s\n",
			ErrorName(error));
		return;
	}

	BMessage message(kMsgSnapshot);
	if (message.AddData("snapshot", B_RAW_TYPE, writer.Data().data(),
			writer.Data().size()) != B_OK) {
		return;
	}
	status_t status = target.SendMessage(&message);
	if (_DebugEnabled()) {
		fprintf(stderr, "candidate window: posted bytes=%zu status=%s\n",
			writer.Data().size(), strerror(status));
	}
}


void
CandidateWindow::PostAnchor(const BMessenger& target, const BPoint& point,
	float lineHeight)
{
	BMessage message(kMsgAnchor);
	if (message.AddPoint("anchor", point) == B_OK
		&& message.AddFloat("lineHeight", lineHeight) == B_OK) {
		target.SendMessage(&message);
	}
}


void
CandidateWindow::SetFrontend(const BMessenger& frontend)
{
	if (fView != NULL)
		fView->SetFrontend(frontend);
}


void
CandidateWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSnapshot:
		{
			const void* data = NULL;
			ssize_t size = 0;
			if (message->FindData("snapshot", B_RAW_TYPE, &data, &size)
					!= B_OK || data == NULL || size <= 0) {
				return;
			}
			wire::Reader reader(static_cast<const uint8_t*>(data),
				static_cast<size_t>(size));
			Snapshot snapshot;
			if (wire::DecodeSnapshot(reader, snapshot) != Error::kOk)
				return;
			_ApplySnapshot(snapshot);
			return;
		}

		case kMsgHide:
			_Hide();
			return;

		case kMsgAnchor:
		{
			BPoint point;
			float lineHeight = 16;
			if (message->FindPoint("anchor", &point) == B_OK)
				fAnchor = point;
			if (message->FindFloat("lineHeight", &lineHeight) == B_OK)
				fLineHeight = lineHeight;
			fHasAnchor = true;
			_Place();
			return;
		}

		default:
			BWindow::MessageReceived(message);
			return;
	}
}


void
CandidateWindow::_ApplySnapshot(const Snapshot& snapshot)
{
	if (fView == NULL)
		return;

	if (_DebugEnabled()) {
		fprintf(stderr, "candidate window: preedit=%d candidates=%zu\n",
			static_cast<int>(snapshot.composition.preedit.size()),
			snapshot.menu.candidates.size());
		if (!snapshot.menu.candidates.empty()) {
			fprintf(stderr, "candidate window: first label=\"%s\" "
				"text=\"%s\"\n", snapshot.menu.candidates[0].label.c_str(),
				snapshot.menu.candidates[0].text.c_str());
		}
	}

	if (snapshot.composition.preedit.empty()
		|| snapshot.menu.candidates.empty()) {
		_Hide();
		return;
	}

	std::vector<std::string> texts;
	std::vector<std::string> labels;
	std::vector<std::string> comments;
	texts.reserve(snapshot.menu.candidates.size());
	labels.reserve(snapshot.menu.candidates.size());
	comments.reserve(snapshot.menu.candidates.size());
	for (size_t i = 0; i < snapshot.menu.candidates.size(); i++) {
		texts.push_back(snapshot.menu.candidates[i].text);
		labels.push_back(snapshot.menu.candidates[i].label);
		comments.push_back(snapshot.menu.candidates[i].comment);
	}
	fView->SetCandidates(texts, labels, comments,
		snapshot.menu.highlighted, snapshot.menu.pageNumber);
	_Place();
	if (IsHidden())
		Show();
	Sync();
	if (_DebugEnabled()) {
		fprintf(stderr, "candidate window: show hidden=%d "
			"frame=(%.0f,%.0f,%.0f,%.0f)\n", IsHidden() ? 1 : 0,
			Frame().left, Frame().top, Frame().right, Frame().bottom);
	}
}


void
CandidateWindow::_Hide()
{
	if (fView != NULL)
		fView->Clear();
	/* Hide the real window rather than parking a visible window off
	   screen.  The old constructor-time Hide() raced with Run(); that
	   ordering bug is gone, so normal Hide()/Show() is now safe and does
	   not leave a white frame behind. */
	if (!IsHidden())
		Hide();
	Sync();
	if (_DebugEnabled()) {
		fprintf(stderr, "candidate window: hide hidden=%d "
			"frame=(%.0f,%.0f)\n", IsHidden() ? 1 : 0, Frame().left,
			Frame().top);
	}
}


void
CandidateWindow::_Place()
{
	if (fView == NULL)
		return;

	const float width = fView->PreferredWidth();
	const float height = fView->PreferredHeight();
	/* Pick the screen that actually contains the client's caret. Using the
	   screen of this window (initially at 0,0) would place the candidate
	   panel on the primary monitor on a multi-monitor desktop. */
	BScreen screen(this);
	BRect frame = screen.Frame();
	if (fHasAnchor) {
		BScreen candidate(B_MAIN_SCREEN_ID);
		while (candidate.IsValid()) {
			const BRect candidateFrame = candidate.Frame();
			if (candidateFrame.Contains(fAnchor)) {
				frame = candidateFrame;
				break;
			}
			if (candidate.SetToNext() != B_OK)
				break;
		}
	}

	float x;
	float y;
	const float gap = 6.0f;
	if (fHasAnchor) {
		/* Clients report the top of the caret line plus its height
		   (BTextView::PointAt semantics); some report a zero height, so a
		   sane minimum is enforced.  The line itself is kept clear on both
		   sides: the fallback BottomlineWindow is a floating window that is
		   raised on every preedit update, so a panel that merely touches its
		   frame ends up painted over. */
		const float lineHeight = std::max(8.0f,
			std::min(fLineHeight, 64.0f));
		const float lineTop = fAnchor.y;
		const float lineBottom = fAnchor.y + lineHeight;

		const float below = lineBottom + gap;
		const float above = lineTop - height - gap;

		/* In the lower part of the screen there is rarely room below the
		   caret and that band is exactly where the BottomlineWindow lives,
		   so prefer the space above the caret line there. */
		const bool lowerScreen
			= fAnchor.y > frame.top + frame.Height() * 0.55f;
		if (lowerScreen || below + height > frame.bottom - 4)
			y = above;
		else
			y = below;

		x = fAnchor.x;
	} else {
		x = frame.right - width - 12;
		y = frame.bottom - height - 12;
	}

	x = std::max(frame.left + 4.0f, std::min(x, frame.right - width - 4));
	y = std::max(frame.top + 4.0f, std::min(y, frame.bottom - height - 4));

	/* Keep the panel out of the pre-edit line.  When the preferred side of
	   the caret collides with it, try the opposite side first and only then
	   move the panel to the free side of the pre-edit line itself. */
	BRect keepOut = _BottomlineRect(frame);
	keepOut.InsetBy(-2.0f, -2.0f);
	BRect panel(x, y, x + width, y + height);
	if (panel.Intersects(keepOut)) {
		const float lineHeight = std::max(8.0f,
			std::min(fLineHeight, 64.0f));
		const float otherY = y <= fAnchor.y
			? fAnchor.y + lineHeight + gap
			: fAnchor.y - height - gap;
		BRect other(x, otherY, x + width, otherY + height);
		if (!other.Intersects(keepOut))
			y = otherY;
		else if (fAnchor.y >= keepOut.bottom)
			y = keepOut.top - height - gap;
		else
			y = keepOut.bottom + gap;
		y = std::max(frame.top + 4.0f,
			std::min(y, frame.bottom - height - 4));
	}

	ResizeTo(width, height);
	MoveTo(x, y);

	if (_DebugEnabled()) {
		fprintf(stderr, "candidate window: place anchor=%d x=%.1f y=%.1f "
			"line=%.1f panel=%.0fx%.0f rect=(%.0f,%.0f)\n",
			fHasAnchor ? 1 : 0, fAnchor.x, fAnchor.y, fLineHeight, width,
			height, x, y);
	}
}


} // namespace haikurime

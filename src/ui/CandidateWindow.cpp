/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "CandidateWindow.h"

#include <InterfaceDefs.h>
#include <Screen.h>
#include <String.h>
#include <View.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "../common/Wire.h"


namespace haikurime {


const uint32 kMsgSnapshot = 'HCUP';
const uint32 kMsgHide = 'HCHD';
const uint32 kMsgAnchor = 'HCAN';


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
		const std::vector<std::string>& comments, int32 highlighted)
	{
		fTexts = texts;
		fLabels = labels;
		fComments = comments;
		fHighlighted = highlighted;
		if (fHighlighted < 0
			|| static_cast<size_t>(fHighlighted) >= fTexts.size()) {
			fHighlighted = 0;
		}
		_ResizeToFit();
		Invalidate();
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

		const float rowHeight = _RowHeight();
		font_height fontMetrics;
		be_plain_font->GetHeight(&fontMetrics);

		for (size_t i = 0; i < fTexts.size(); i++) {
			const float top = i * rowHeight;
			const BRect row(0, top, fWidth, top + rowHeight - 1);
			if (static_cast<int32>(i) == fHighlighted) {
				SetLowColor(ui_color(B_MENU_SELECTED_BACKGROUND_COLOR));
				SetHighColor(ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR));
				FillRect(row, B_SOLID_LOW);
			} else {
				SetLowColor(ui_color(B_MENU_BACKGROUND_COLOR));
				SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
			}

			float x = 6;
			const float baseline = top + fontMetrics.ascent + 3;
			if (i < fLabels.size() && !fLabels[i].empty()) {
				SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
				DrawString(fLabels[i].c_str(), BPoint(x, baseline));
				x += StringWidth(fLabels[i].c_str()) + 6;
				SetHighColor(ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR));
			}
			DrawString(fTexts[i].c_str(), BPoint(x, baseline));
			x += StringWidth(fTexts[i].c_str()) + 8;

			if (i < fComments.size() && !fComments[i].empty()) {
				SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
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

		float width = 40;
		for (size_t i = 0; i < fTexts.size(); i++) {
			float rowWidth = 12;
			if (i < fLabels.size())
				rowWidth += StringWidth(fLabels[i].c_str()) + 6;
			rowWidth += StringWidth(fTexts[i].c_str());
			if (i < fComments.size() && !fComments[i].empty())
				rowWidth += StringWidth(fComments[i].c_str()) + 8;
			width = std::max(width, rowWidth);
		}
		fWidth = std::min(width + 4, 700.0f);
		fHeight = std::max(rowHeight * fTexts.size(), rowHeight);
	}

	std::vector<std::string>	fTexts;
	std::vector<std::string>	fLabels;
	std::vector<std::string>	fComments;
	int32						fHighlighted;
	float						fWidth = 200;
	float						fHeight = 40;
};


CandidateWindow::CandidateWindow()
	:
	BWindow(BRect(0, 0, 200, 40), "", B_NO_BORDER_WINDOW_LOOK,
		B_FLOATING_ALL_WINDOW_FEEL,
		B_AVOID_FOCUS | B_NOT_CLOSABLE | B_NOT_ZOOMABLE | B_NOT_MINIMIZABLE
			| B_NOT_RESIZABLE | B_WILL_ACCEPT_FIRST_CLICK),
	fAnchor(),
	fLineHeight(16),
	fHasAnchor(false)
{
	SetTitle("Rime");
	fView = new(std::nothrow) CandidateView();
	if (fView != NULL)
		AddChild(fView);
	Hide();
	/* Start the window looper without showing the window; otherwise the
	   first snapshot message would sit in the port forever because Show()
	   is only called by that very message. */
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
	fprintf(stderr, "candidate window: posted bytes=%zu status=%s\n",
		writer.Data().size(), strerror(status));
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

	fprintf(stderr, "candidate window: preedit=%d candidates=%zu\n",
		static_cast<int>(snapshot.composition.preedit.size()),
		snapshot.menu.candidates.size());
	if (!snapshot.menu.candidates.empty()) {
		fprintf(stderr, "candidate window: first label=\"%s\" text=\"%s\"\n",
			snapshot.menu.candidates[0].label.c_str(),
			snapshot.menu.candidates[0].text.c_str());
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
		snapshot.menu.highlighted);
	_Place();
	Show();
}


void
CandidateWindow::_Hide()
{
	fprintf(stderr, "candidate window: hide\n");
	if (fView != NULL)
		fView->Clear();
	Hide();
}


void
CandidateWindow::_Place()
{
	fprintf(stderr, "candidate window: place anchor=%d x=%.1f y=%.1f\n",
		fHasAnchor ? 1 : 0, fAnchor.x, fAnchor.y);
	if (fView == NULL)
		return;

	const float width = fView->PreferredWidth();
	const float height = fView->PreferredHeight();
	BScreen screen(this);
	BRect frame = screen.Frame();

	float x;
	float y;
	if (fHasAnchor) {
		x = fAnchor.x;
		y = fAnchor.y + fLineHeight + 4;
		if (y + height > frame.bottom - 4)
			y = fAnchor.y - height - 4;
	} else {
		x = frame.right - width - 12;
		y = frame.bottom - height - 12;
	}

	x = std::max(frame.left + 4.0f, std::min(x, frame.right - width - 4));
	y = std::max(frame.top + 4.0f, std::min(y, frame.bottom - height - 4));

	ResizeTo(width, height);
	MoveTo(x, y);
}


} // namespace haikurime

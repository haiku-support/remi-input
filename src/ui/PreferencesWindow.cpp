/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "PreferencesWindow.h"

#include <cstdio>

#include <Button.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Message.h>
#include <Path.h>
#include <Roster.h>
#include <StringView.h>

#include <new>


namespace haikurime {


const uint32 kMsgShowPreferences = 'HRps';
const uint32 kMsgPrefsRequestSchemas = 'HRpq';
const uint32 kMsgPrefsSchemaList = 'HRpl';
const uint32 kMsgPrefsSelectSchema = 'HRpc';


PreferencesWindow::PreferencesWindow(const BMessenger& engine)
	:
	BWindow(BRect(180, 140, 620, 420), "Rime 设置",
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fEngine(engine),
	fSchemaButton(NULL),
	fSchemaMenu(NULL),
	fStatus(NULL)
{
	BStringView* heading = new(std::nothrow) BStringView("heading",
		"Rime 输入法设置");
	BStringView* hint = new(std::nothrow) BStringView("hint",
		"设置由引擎进程保存；不会直接修改活动用户词典。");
	fStatus = new(std::nothrow) BStringView("status", "正在读取方案…");
	fSchemaMenu = new(std::nothrow) BPopUpMenu("方案");
	fSchemaButton = new(std::nothrow) BButton("选择方案",
		new BMessage('HRpb'));
	if (fSchemaMenu != NULL)
		fSchemaMenu->AddItem(new BMenuItem("加载中", NULL));

	BButton* openUserData = new(std::nothrow) BButton("打开用户目录",
		new BMessage('HRpo'));
	BButton* close = new(std::nothrow) BButton("关闭",
		new BMessage(B_QUIT_REQUESTED));

	if (heading != NULL && hint != NULL && fStatus != NULL
		&& fSchemaButton != NULL && openUserData != NULL && close != NULL) {
		BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
			.SetInsets(16, 16, 16, 16)
			.Add(heading)
			.Add(hint)
			.Add(fSchemaButton)
			.Add(fStatus)
			.AddGroup(B_HORIZONTAL, 8)
				.Add(openUserData)
				.AddGlue()
				.Add(close)
				.End()
			.End();
	}

}


void
PreferencesWindow::RequestSchemas()
{
	BMessage request(kMsgPrefsRequestSchemas);
	fprintf(stderr, "prefs: request schemas valid=%d\n",
		fEngine.IsValid() ? 1 : 0);
	fEngine.SendMessage(&request);
}


PreferencesWindow::~PreferencesWindow()
{
	delete fSchemaMenu;
	fSchemaMenu = NULL;
}


bool
PreferencesWindow::QuitRequested()
{
	return true;
}


void
PreferencesWindow::MessageReceived(BMessage* message)
{
	if (message == NULL)
		return;

	if (message->what == kMsgPrefsSchemaList) {
		fprintf(stderr, "prefs: schema list received\n");
		if (fSchemaMenu == NULL)
			return;
		while (fSchemaMenu->CountItems() > 0) {
			BMenuItem* item = fSchemaMenu->RemoveItem(static_cast<int32>(0));
			delete item;
		}
		const char* id = NULL;
		const char* name = NULL;
		int32 count = 0;
		for (int32 i = 0; message->FindString("id", i, &id) == B_OK; i++) {
			if (message->FindString("name", i, &name) != B_OK)
				name = id;
			BMessage select(kMsgPrefsSelectSchema);
			select.AddString("id", id);
			BMenuItem* item = new(std::nothrow) BMenuItem(name, &select);
			if (item != NULL) {
				fSchemaMenu->AddItem(item);
				count++;
			}
		}
		if (fStatus != NULL) {
			fStatus->SetText(count > 0 ? "选择方案后立即切换到该方案。"
				: "没有可用方案；请先部署 Rime 数据。");
		}
		if (count > 0)
			fSchemaMenu->ItemAt(0)->SetMarked(true);
		return;
	}

	if (message->what == kMsgPrefsSelectSchema) {
		const char* id = NULL;
		if (message->FindString("id", &id) == B_OK) {
			BMessage request(kMsgPrefsSelectSchema);
			request.AddString("id", id);
			fEngine.SendMessage(&request);
			if (fStatus != NULL)
				fStatus->SetText("正在切换方案…");
		}
		return;
	}

	if (message->what == 'HRpb') {
		if (fSchemaButton != NULL && fSchemaMenu != NULL) {
			BPoint where = fSchemaButton->ConvertToScreen(
				BPoint(0, fSchemaButton->Bounds().bottom + 1));
			fSchemaMenu->Go(where, true, true, false);
		}
		return;
	}

	if (message->what == 'HRpo') {
		BPath path;
		if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) == B_OK) {
			path.Append("HaikuRime");
			BMessage open(B_REFS_RECEIVED);
			entry_ref ref;
			if (get_ref_for_path(path.Path(), &ref) == B_OK) {
				open.AddRef("refs", &ref);
				be_roster->Launch("application/x-vnd.Be-TRAK", &open);
			}
		}
		return;
	}

	BWindow::MessageReceived(message);
}


} // namespace haikurime

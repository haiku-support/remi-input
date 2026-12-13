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
const uint32 kMsgPreferencesClosed = 'HRpX';
const uint32 kMsgPrefsRequestSchemas = 'HRpq';
const uint32 kMsgPrefsSchemaList = 'HRpl';
const uint32 kMsgPrefsSelectSchema = 'HRpc';
const uint32 kMsgPrefsDeploy = 'HRpd';
const uint32 kMsgPrefsSync = 'HRpy';
const uint32 kMsgPrefsBackup = 'HRpk';


PreferencesWindow::PreferencesWindow(const BMessenger& engine)
	:
	BWindow(BRect(180, 140, 620, 420), "Rime 设置",
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fEngine(engine),
	fSchemaButton(NULL),
	fStatus(NULL)
{
	BStringView* heading = new(std::nothrow) BStringView("heading",
		"Rime 输入法设置");
	BStringView* hint = new(std::nothrow) BStringView("hint",
		"设置由引擎进程保存；不会直接修改活动用户词典。");
	fStatus = new(std::nothrow) BStringView("status", "正在读取方案…");
	fSchemaButton = new(std::nothrow) BButton("选择方案",
		new BMessage('HRpb'));

	BButton* openUserData = new(std::nothrow) BButton("打开用户目录",
		new BMessage('HRpo'));
	BButton* deploy = new(std::nothrow) BButton("重新部署",
		new BMessage(kMsgPrefsDeploy));
	BButton* sync = new(std::nothrow) BButton("手动同步",
		new BMessage(kMsgPrefsSync));
	BButton* backup = new(std::nothrow) BButton("备份用户数据",
		new BMessage(kMsgPrefsBackup));
	BButton* close = new(std::nothrow) BButton("关闭",
		new BMessage(B_QUIT_REQUESTED));

	if (heading != NULL && hint != NULL && fStatus != NULL
		&& fSchemaButton != NULL && openUserData != NULL && deploy != NULL
		&& sync != NULL && backup != NULL && close != NULL) {
		BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
			.SetInsets(16, 16, 16, 16)
			.Add(heading)
			.Add(hint)
			.Add(fSchemaButton)
			.Add(fStatus)
			.AddGroup(B_HORIZONTAL, 8)
				.Add(deploy)
				.Add(sync)
				.Add(backup)
				.End()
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
}


bool
PreferencesWindow::QuitRequested()
{
	/* BWindow deletes itself after QuitRequested returns. Tell the engine
	   before that happens so it does not keep a stale window pointer. */
	if (fEngine.IsValid()) {
		BMessage closed(kMsgPreferencesClosed);
		fEngine.SendMessage(&closed);
	}
	return true;
}


void
PreferencesWindow::MessageReceived(BMessage* message)
{
	if (message == NULL)
		return;

	if (message->what == kMsgPrefsSchemaList) {
		fprintf(stderr, "prefs: schema list received\n");
		fSchemas.clear();
		const char* id = NULL;
		const char* name = NULL;
		for (int32 i = 0; message->FindString("id", i, &id) == B_OK; i++) {
			if (message->FindString("name", i, &name) != B_OK)
				name = id;
			SchemaEntry entry;
			entry.id = id;
			entry.name = name;
			fSchemas.push_back(entry);
		}
		if (fStatus != NULL) {
			fStatus->SetText(!fSchemas.empty()
				? "选择方案后立即切换到该方案。"
				: "没有可用方案；请先部署 Rime 数据。");
		}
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
		if (fSchemaButton == NULL)
			return;
		/* The popup is deliberately local: BWindow does not own it, and a
		   persistent menu made the window destructor double-free it on
		   this Haiku revision. */
		BPopUpMenu menu("方案");
		for (size_t i = 0; i < fSchemas.size(); i++) {
			BMessage* select = new(std::nothrow) BMessage(
				kMsgPrefsSelectSchema);
			if (select == NULL)
				continue;
			if (select->AddString("id", fSchemas[i].id.c_str()) != B_OK) {
				delete select;
				continue;
			}
			BMenuItem* item = new(std::nothrow) BMenuItem(
				fSchemas[i].name.c_str(), select);
			if (item == NULL) {
				delete select;
				continue;
			}
			menu.AddItem(item);
		}
		if (menu.CountItems() == 0)
			return;
		menu.SetTargetForItems(this);
		BPoint where = fSchemaButton->ConvertToScreen(
			BPoint(0, fSchemaButton->Bounds().bottom + 1));
		menu.Go(where, true, true, false);
		return;
	}

	if (message->what == kMsgPrefsDeploy
		|| message->what == kMsgPrefsSync
		|| message->what == kMsgPrefsBackup) {
		BMessage request(message->what);
		fEngine.SendMessage(&request);
		if (fStatus != NULL) {
			fStatus->SetText(message->what == kMsgPrefsDeploy
				? "正在重新部署…" : (message->what == kMsgPrefsSync
					? "正在同步…" : "正在创建备份…"));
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

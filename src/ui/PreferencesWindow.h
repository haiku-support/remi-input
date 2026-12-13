/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_UI_PREFERENCES_WINDOW_H
#define HAIKURIME_UI_PREFERENCES_WINDOW_H


#include <Messenger.h>
#include <StringView.h>
#include <Window.h>

#include <string>
#include <vector>

class BButton;


namespace haikurime {


extern const uint32 kMsgShowPreferences;
extern const uint32 kMsgPreferencesClosed;
extern const uint32 kMsgPrefsRequestSchemas;
extern const uint32 kMsgPrefsSchemaList;
extern const uint32 kMsgPrefsSelectSchema;
extern const uint32 kMsgPrefsDeploy;
extern const uint32 kMsgPrefsSync;
extern const uint32 kMsgPrefsBackup;


/*! Native settings window owned by the engine process.

	It only sends schema requests to the serialized engine handler; it never
	touches librime or the user database itself. The schema popup is created
	on demand and destroyed before returning, so no menu ownership is shared
	with the window.
*/
class PreferencesWindow : public BWindow {
public:
	explicit PreferencesWindow(const BMessenger& engine);
	~PreferencesWindow() override;

	void RequestSchemas();
	void MessageReceived(BMessage* message) override;
	bool QuitRequested() override;

private:
	struct SchemaEntry {
		std::string	id;
		std::string	name;
	};

	BMessenger	fEngine;
	BButton*	fSchemaButton;
	BStringView*	fStatus;
	std::vector<SchemaEntry> fSchemas;
};


} // namespace haikurime


#endif // HAIKURIME_UI_PREFERENCES_WINDOW_H

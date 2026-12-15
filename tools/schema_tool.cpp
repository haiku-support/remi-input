/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Lists the engine's schemas or selects one by id.
 * Usage: schema_tool [list|<schema-id>]
 */
#include <Application.h>
#include <Message.h>
#include <Messenger.h>
#include <stdio.h>
#include <string.h>


static const char* kEngineSignature = "application/x-vnd.HaikuRime-engine";


int
main(int argc, char** argv)
{
	BApplication app("application/x-vnd.HaikuRime-schema-tool");
	BMessenger engine(kEngineSignature);
	if (!engine.IsValid()) {
		fprintf(stderr, "engine is not running\n");
		return 1;
	}

	if (argc < 2 || strcmp(argv[1], "list") == 0) {
		BMessage request('HRmq');
		BMessage reply;
		status_t status = engine.SendMessage(&request, &reply, 2000000);
		if (status != B_OK) {
			fprintf(stderr, "schema list failed: %s\n", strerror(status));
			return 1;
		}
		const char* id = NULL;
		for (int32 i = 0; reply.FindString("id", i, &id) == B_OK; i++) {
			const char* name = id;
			reply.FindString("name", i, &name);
			printf("%s\t%s\n", id, name);
		}
		return 0;
	}

	BMessage message('RTsc');
	message.AddString("id", argv[1]);
	status_t status = engine.SendMessage(&message);
	if (status != B_OK) {
		fprintf(stderr, "select %s failed: %s\n", argv[1], strerror(status));
		return 1;
	}
	printf("selected %s\n", argv[1]);
	return 0;
}

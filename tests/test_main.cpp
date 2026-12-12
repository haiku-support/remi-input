/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "TestHarness.h"


namespace harness {


std::vector<TestCase>&
Registry()
{
	static std::vector<TestCase> registry;
	return registry;
}


int&
FailureCount()
{
	static int failures = 0;
	return failures;
}


int&
CheckCount()
{
	static int checks = 0;
	return checks;
}


} // namespace harness


int
main()
{
	const std::vector<harness::TestCase>& tests = harness::Registry();
	for (size_t i = 0; i < tests.size(); i++) {
		fprintf(stderr, "[ RUN      ] %s\n", tests[i].name);
		tests[i].function();
	}
	fprintf(stderr, "\n%zu tests, %d checks, %d failures\n", tests.size(),
		harness::CheckCount(), harness::FailureCount());
	return harness::FailureCount() == 0 ? 0 : 1;
}

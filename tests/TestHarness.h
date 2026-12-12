/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 *
 * Minimal test harness. Deliberately dependency free so the same tests run
 * on Haiku and on the Linux reference machine.
 */
#ifndef HAIKURIME_TESTS_TEST_HARNESS_H
#define HAIKURIME_TESTS_TEST_HARNESS_H


#include <cstdio>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>


namespace harness {


struct TestCase {
	const char*	name;
	void		(*function)();
};


std::vector<TestCase>& Registry();
int& FailureCount();
int& CheckCount();

struct Registrar {
	Registrar(const char* name, void (*function)())
	{
		TestCase test;
		test.name = name;
		test.function = function;
		Registry().push_back(test);
	}
};


inline void
Check(bool condition, const char* expression, const char* file, int line)
{
	CheckCount()++;
	if (condition)
		return;
	FailureCount()++;
	fprintf(stderr, "%s:%d: check failed: %s\n", file, line, expression);
}


template<typename T>
std::string
Show(const T& value)
{
	if constexpr (std::is_enum<T>::value) {
		return std::to_string(static_cast<long long>(value));
	} else {
		std::ostringstream stream;
		stream << value;
		return stream.str();
	}
}


inline std::string
Show(const std::string& value)
{
	return "\"" + value + "\"";
}


inline std::string
Show(const char* value)
{
	return std::string("\"") + (value == NULL ? "(null)" : value) + "\"";
}


inline std::string
Show(uint8_t value)
{
	return std::to_string(static_cast<unsigned int>(value));
}


inline std::string
Show(bool value)
{
	return value ? "true" : "false";
}


template<typename A, typename B>
void
CheckEqual(const A& expected, const B& actual, const char* expectedText,
	const char* actualText, const char* file, int line)
{
	CheckCount()++;
	if (expected == actual)
		return;
	FailureCount()++;
	fprintf(stderr, "%s:%d: check failed: %s == %s\n  expected: %s\n"
		"  actual:   %s\n", file, line, expectedText, actualText,
		Show(expected).c_str(), Show(actual).c_str());
}


} // namespace harness


#define HAR_TEST(name) \
	static void name(); \
	static ::harness::Registrar name##Registrar(#name, name); \
	static void name()

#define HAR_CHECK(condition) \
	::harness::Check((condition), #condition, __FILE__, __LINE__)

#define HAR_CHECK_EQ(expected, actual) \
	::harness::CheckEqual((expected), (actual), #expected, #actual, \
		__FILE__, __LINE__)

#define HAR_CHECK_MSG(condition, message) \
	do { \
		::harness::Check((condition), (message), __FILE__, __LINE__); \
	} while (0)


#endif // HAIKURIME_TESTS_TEST_HARNESS_H

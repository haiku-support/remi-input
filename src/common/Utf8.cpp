/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "Utf8.h"


namespace haikurime {
namespace utf8 {


bool
IsValid(const std::string& text, size_t* errorOffset)
{
	size_t offset = 0;
	while (offset < text.size()) {
		uint32_t codePoint;
		if (!DecodeNext(text, offset, codePoint)) {
			if (errorOffset != NULL)
				*errorOffset = offset;
			return false;
		}
	}
	return true;
}


bool
IsBoundary(const std::string& text, size_t byteOffset)
{
	if (byteOffset == 0 || byteOffset >= text.size())
		return true;
	return (static_cast<unsigned char>(text[byteOffset]) & 0xc0) != 0x80;
}


size_t
CharCount(const std::string& text)
{
	size_t offset = 0;
	size_t count = 0;
	while (offset < text.size()) {
		uint32_t codePoint;
		size_t previous = offset;
		if (DecodeNext(text, offset, codePoint)) {
			count++;
			continue;
		}
		/* Invalid byte: count it once and move on. */
		offset = previous + 1;
		count++;
	}
	return count;
}


bool
DecodeNext(const std::string& text, size_t& offset, uint32_t& codePoint)
{
	if (offset >= text.size())
		return false;

	const unsigned char first = static_cast<unsigned char>(text[offset]);
	if (first < 0x80) {
		codePoint = first;
		offset++;
		return true;
	}

	size_t length;
	uint32_t value;
	uint32_t minimum;
	if ((first & 0xe0) == 0xc0) {
		length = 2;
		value = first & 0x1f;
		minimum = 0x80;
	} else if ((first & 0xf0) == 0xe0) {
		length = 3;
		value = first & 0x0f;
		minimum = 0x800;
	} else if ((first & 0xf8) == 0xf0) {
		length = 4;
		value = first & 0x07;
		minimum = 0x10000;
	} else {
		return false;
	}

	if (offset + length > text.size())
		return false;

	for (size_t i = 1; i < length; i++) {
		const unsigned char continuation
			= static_cast<unsigned char>(text[offset + i]);
		if ((continuation & 0xc0) != 0x80)
			return false;
		value = (value << 6) | (continuation & 0x3f);
	}

	if (value < minimum || value > 0x10ffff)
		return false;
	if (value >= 0xd800 && value <= 0xdfff)
		return false;

	codePoint = value;
	offset += length;
	return true;
}


std::string
Encode(uint32_t codePoint)
{
	if (codePoint > 0x10ffff || (codePoint >= 0xd800 && codePoint <= 0xdfff))
		return std::string();

	std::string result;
	if (codePoint < 0x80) {
		result.push_back(static_cast<char>(codePoint));
	} else if (codePoint < 0x800) {
		result.push_back(static_cast<char>(0xc0 | (codePoint >> 6)));
		result.push_back(static_cast<char>(0x80 | (codePoint & 0x3f)));
	} else if (codePoint < 0x10000) {
		result.push_back(static_cast<char>(0xe0 | (codePoint >> 12)));
		result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3f)));
		result.push_back(static_cast<char>(0x80 | (codePoint & 0x3f)));
	} else {
		result.push_back(static_cast<char>(0xf0 | (codePoint >> 18)));
		result.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3f)));
		result.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3f)));
		result.push_back(static_cast<char>(0x80 | (codePoint & 0x3f)));
	}
	return result;
}


size_t
ClampToBoundary(const std::string& text, size_t byteOffset)
{
	if (byteOffset > text.size())
		byteOffset = text.size();
	while (byteOffset > 0 && byteOffset < text.size()
			&& !IsBoundary(text, byteOffset)) {
		byteOffset--;
	}
	return byteOffset;
}


size_t
ByteOffsetFromCharIndex(const std::string& text, size_t charIndex)
{
	size_t offset = 0;
	while (offset < text.size() && charIndex > 0) {
		uint32_t codePoint;
		if (!DecodeNext(text, offset, codePoint))
			offset++;
		charIndex--;
	}
	if (offset > text.size())
		offset = text.size();
	return offset;
}


size_t
Truncate(const std::string& text, size_t maxBytes, std::string& out)
{
	if (text.size() <= maxBytes) {
		out = text;
		return out.size();
	}
	size_t offset = ClampToBoundary(text, maxBytes);
	out.assign(text, 0, offset);
	return offset;
}


} // namespace utf8
} // namespace haikurime

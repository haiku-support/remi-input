/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef HAIKURIME_COMMON_UTF8_H
#define HAIKURIME_COMMON_UTF8_H


#include <cstddef>
#include <cstdint>
#include <string>


namespace haikurime {
namespace utf8 {


/*! Strict UTF-8 validation: rejects overlong forms, surrogates, values
	above U+10FFFF, truncated sequences and stray continuation bytes.
	If \a errorOffset is not NULL it receives the offset of the first
	invalid byte.
*/
bool IsValid(const std::string& text, size_t* errorOffset = NULL);

/*! Returns true if |byteOffset| is 0, text.size(), or points at a
	non-continuation byte. */
bool IsBoundary(const std::string& text, size_t byteOffset);

/*! Number of code points. The text must be valid UTF-8; invalid bytes
	are counted as one code point each so callers cannot loop forever. */
size_t CharCount(const std::string& text);

/*! Decodes the code point starting at |offset|. On success advances
	|offset| past the sequence. On failure leaves |offset| unchanged
	and returns false. */
bool DecodeNext(const std::string& text, size_t& offset,
	uint32_t& codePoint);

/*! Encodes a Unicode scalar value. Returns an empty string for
	surrogates and values above U+10FFFF. */
std::string Encode(uint32_t codePoint);

/*! Offset of the first byte of the character containing |byteOffset|,
	i.e. rounds down to a code point boundary. */
size_t ClampToBoundary(const std::string& text, size_t byteOffset);

/*! Byte offset of the |charIndex|-th code point; |charIndex| is clamped
	to CharCount(). */
size_t ByteOffsetFromCharIndex(const std::string& text, size_t charIndex);

/*! Copies at most |maxBytes| bytes of \a text to \a out, cutting at a
	code point boundary. Returns the number of bytes copied. */
size_t Truncate(const std::string& text, size_t maxBytes, std::string& out);


} // namespace utf8
} // namespace haikurime


#endif // HAIKURIME_COMMON_UTF8_H

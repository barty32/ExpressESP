#pragma once

// String type of the library and helpers that hide the API differences between Arduino String and std::string.
// Do not rename this file to string.h: the include directory is on the include path and it would shadow <string.h>.

#include <cstddef>
#include <string>

#ifdef ARDUINO
	#include <Arduino.h>
#endif

namespace express {

// String type used by the library. Select std::string with the build flag -DEXPRESS_USE_STD_STRING.
#if defined(ARDUINO) && !defined(EXPRESS_USE_STD_STRING)
	#define EXPRESS_ARDUINO_STRING 1
using string_t = ::String;
#else
using string_t = std::string;
#endif

// Helpers for operations whose member functions differ between Arduino String and std::string.
namespace str {

/**
 * Checks whether the string has zero length.
 *
 * @param s String to check.
 * @return `true` if `s` is empty.
 */
inline bool isEmpty(const string_t &s) {
#ifdef EXPRESS_ARDUINO_STRING
	return s.isEmpty();
#else
	return s.empty();
#endif
}

/**
 * Appends `len` bytes from `ptr` to `s`. The bytes may contain NUL characters.
 *
 * @param s String to append to.
 * @param ptr Pointer to the bytes to append.
 * @param len Number of bytes to append.
 */
inline void append(string_t &s, const char *ptr, size_t len) {
#ifdef EXPRESS_ARDUINO_STRING
	s.concat(ptr, len);
#else
	s.append(ptr, len);
#endif
}

} // namespace str

} // namespace express

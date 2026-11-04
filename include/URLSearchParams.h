#pragma once

#include "common.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace express {

/**
 * Utility for working with the query string of a URL, a port of the WHATWG `URLSearchParams`.
 *
 * Strings are UTF-8. Every name and value stored in the list is well-formed UTF-8 (a USVString):
 * invalid byte sequences are replaced with U+FFFD, as the IDL conversion in the spec does.
 *
 * @see https://url.spec.whatwg.org/#interface-urlsearchparams
 */
class URLSearchParams {

	std::vector<std::pair<string_t, string_t>> list;

  public:

	/**
	 * Creates an empty `URLSearchParams`.
	 */
	URLSearchParams() {}

	/**
	 * Parses a query string. A leading `?` is ignored.
	 *
	 * @param query Query string in `application/x-www-form-urlencoded` format, e.g. `"?a=1&b=2"`.
	 * @see https://url.spec.whatwg.org/#dom-urlsearchparams-urlsearchparams
	 */
	URLSearchParams(const string_t &query) {
		const string_t init = this->toUSVString(query);
		// step 1
		if(init.length() > 0 && init[0] == '?') {
			this->_parse(init.c_str() + 1, init.length() - 1);
		}
		else {
			this->_parse(init.c_str(), init.length());
		}
	}

	/**
	 * Parses a query string. A leading `?` is ignored.
	 *
	 * @param query Query string in `application/x-www-form-urlencoded` format, e.g. `"?a=1&b=2"`.
	 */
	URLSearchParams(const char *query) :
	  URLSearchParams(string_t(query)) {}

	/**
	 * Creates `URLSearchParams` from a list of name-value pairs.
	 *
	 * @param entries Name-value pairs, kept in the given order.
	 */
	URLSearchParams(const std::vector<std::pair<string_t, string_t>> &entries) {
		list.reserve(entries.size());
		for(const auto &pair : entries) {
			list.emplace_back(this->toUSVString(pair.first), this->toUSVString(pair.second));
		}
	}

	/**
	 * Returns the total number of parameters (including duplicate names).
	 *
	 * @return Number of name-value pairs.
	 */
	size_t size() const {
		return list.size();
	}

	/**
	 * Appends a new name-value pair. Existing pairs with the same name are kept.
	 *
	 * @param name Parameter name.
	 * @param value Parameter value.
	 */
	void append(const string_t &name, const string_t &value) {
		list.emplace_back(this->toUSVString(name), this->toUSVString(value));
		this->_update();
	}

	/**
	 * Removes all pairs with the given name.
	 *
	 * @param name Parameter name.
	 */
	void delete_(const string_t &name) {
		std::erase_if(list, [&](const auto &pair) {
			return pair.first == name;
		});
		this->_update();
	}

	/**
	 * Removes all pairs with the given name and value.
	 *
	 * @param name Parameter name.
	 * @param value Parameter value.
	 */
	void delete_(const string_t &name, const string_t &value) {
		std::erase_if(list, [&](const auto &pair) {
			return pair.first == name && pair.second == value;
		});
		this->_update();
	}

	/**
	 * Returns the value of the first pair with the given name.
	 *
	 * @param name Parameter name.
	 * @return Value of the first matching pair.
	 * @throws std::out_of_range If there is no pair with that name (JS returns `null`). Check with `has()` first.
	 */
	const string_t &get(const string_t &name) const {
		auto it = std::find_if(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name;
		});
		if (it != list.end()) {
			return it->second;
		}
		throw std::out_of_range("Key not found");
	}

	/**
	 * Returns a reference to the value of the first pair with the given name.
	 * If there is no such pair, appends one with an empty value. Not part of the JS API.
	 *
	 * @param name Parameter name.
	 * @return Reference to the value. Assigning to it does not check the value for invalid UTF-8.
	 */
	string_t &operator[](const string_t &name) {
		const string_t key = this->toUSVString(name);
		auto it = std::find_if(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == key;
		});
		if(it != list.end()) {
			return it->second;
		}
		list.emplace_back(key, "");
		this->_update();
		return list.back().second;
	}

	/**
	 * Returns the values of all pairs with the given name.
	 *
	 * @param name Parameter name.
	 * @return Values in list order, empty if there is no such pair.
	 */
	std::vector<string_t> getAll(const string_t &name) const {
		std::vector<string_t> values;
		for (const auto &pair : list) {
			if (pair.first == name) {
				values.push_back(pair.second);
			}
		}
		return values;
	}

	/**
	 * Checks whether a pair with the given name exists.
	 *
	 * @param name Parameter name.
	 * @return `true` if at least one pair has that name.
	 */
	bool has(const string_t &name) const {
		return std::any_of(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name;
		});
	}

	/**
	 * Checks whether a pair with the given name and value exists.
	 *
	 * @param name Parameter name.
	 * @param value Parameter value.
	 * @return `true` if at least one pair has that name and value.
	 */
	bool has(const string_t &name, const string_t &value) const {
		return std::any_of(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name && pair.second == value;
		});
	}

	/**
	 * Returns the names of all pairs.
	 *
	 * @return Names in list order, including duplicates.
	 */
	std::vector<string_t> keys() const {
		std::vector<string_t> keys;
		keys.reserve(list.size());
		for (const auto &pair : list) {
			keys.push_back(pair.first);
		}
		return keys;
	}

	/**
	 * Returns the values of all pairs.
	 *
	 * @return Values in list order.
	 */
	std::vector<string_t> values() const {
		std::vector<string_t> values;
		values.reserve(list.size());
		for (const auto &pair : list) {
			values.push_back(pair.second);
		}
		return values;
	}

	/**
	 * Returns all name-value pairs.
	 *
	 * @return Reference to the internal list, in list order.
	 */
	const std::vector<std::pair<string_t, string_t>> &entries() const {
		return list;
	}

	/**
	 * Sets the value of the first pair with the given name and removes the other pairs with that name.
	 * If there is no such pair, appends a new one.
	 *
	 * @param name Parameter name.
	 * @param value New value.
	 * @see https://url.spec.whatwg.org/#dom-urlsearchparams-set
	 */
	void set(const string_t &name, const string_t &value) {
		const string_t key = this->toUSVString(name);
		auto isKey = [&](const auto &pair) {
			return pair.first == key;
		};
		auto it = std::find_if(list.begin(), list.end(), isKey);
		if(it != list.end()) {
			// step 1: set the value of the first match, remove the others
			it->second = this->toUSVString(value);
			list.erase(std::remove_if(std::next(it), list.end(), isKey), list.end());
		}
		else {
			// step 2
			list.emplace_back(key, this->toUSVString(value));
		}
		// step 3
		this->_update();
	}

	/**
	 * Sorts the pairs by name, comparing UTF-16 code units like JS does.
	 * The sort is stable, so pairs with the same name keep their relative order.
	 *
	 * @see https://url.spec.whatwg.org/#dom-urlsearchparams-sort
	 */
	void sort() {
		std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
			return URLSearchParams::lessByCodeUnits(a.first, b.first);
		});
		this->_update();
	}

	/**
	 * Serializes the pairs to a query string, without a leading `?`.
	 *
	 * @return Query string in `application/x-www-form-urlencoded` format, e.g. `"a=1&b=x+y"`.
	 */
	string_t toString() const {
		return this->_serialize();
	}

  protected:

	// https://url.spec.whatwg.org/#concept-urlencoded-parser
	// Input must already be a well-formed UTF-8 string.
	void _parse(const char *input, size_t length) {
		list.clear();

		// step 1: split on '&'
		size_t start = 0;
		while(start <= length) {
			size_t end = start;
			while(end < length && input[end] != '&') {
				end++;
			}

			// step 3.1: skip empty sequences
			if(end > start) {
				// step 3.2 / 3.3: split on the first '='
				size_t eq = start;
				while(eq < end && input[eq] != '=') {
					eq++;
				}

				// steps 3.4 - 3.5: replace '+' with space, percent-decode, UTF-8 decode
				string_t name = this->toUSVString(this->percentDecode(input + start, eq - start));
				string_t value = eq < end ? this->toUSVString(this->percentDecode(input + eq + 1, end - eq - 1)) : string_t("");

				// step 3.6
				list.emplace_back(std::move(name), std::move(value));
			}

			start = end + 1;
		}
	}

	// https://url.spec.whatwg.org/#concept-urlencoded-serializer
	string_t _serialize() const {
		// step 2
		string_t output;

		for(const auto &pair : list) {
			// step 3.4
			if(!str::isEmpty(output)) {
				output += '&';
			}

			// step 3.5
			output += this->URLEncodedByteSerialize(pair.first);
			output += '=';
			output += this->URLEncodedByteSerialize(pair.second);
		}

		// step 4
		return output;
	}

	// https://url.spec.whatwg.org/#concept-urlsearchparams-update
	// There is no associated URL object yet, so there is nothing to update.
	void _update() {

	}

	// https://url.spec.whatwg.org/#concept-urlencoded-byte-serializer
	// (application/x-www-form-urlencoded percent-encode set, space as '+')
	static string_t URLEncodedByteSerialize(const string_t &input) {
		static const char hex[] = "0123456789ABCDEF";

		// step 1
		string_t output;
		output.reserve(input.length());

		// step 2
		for(size_t i = 0; i < input.length(); i++) {
			const uint8_t byt = static_cast<uint8_t>(input[i]);

			if(byt == 0x20) {
				output += '+';
			}
			else if(byt == 0x2A || byt == 0x2D || byt == 0x2E || byt == 0x5F
			        || (byt >= 0x30 && byt <= 0x39)
			        || (byt >= 0x41 && byt <= 0x5A)
			        || (byt >= 0x61 && byt <= 0x7A)) {
				output += static_cast<char>(byt);
			}
			else {
				output += '%';
				output += hex[byt >> 4];
				output += hex[byt & 0x0F];
			}
		}

		// step 3
		return output;
	}

	static int hexValue(char c) {
		if(c >= '0' && c <= '9') return c - '0';
		if(c >= 'A' && c <= 'F') return c - 'A' + 10;
		if(c >= 'a' && c <= 'f') return c - 'a' + 10;
		return -1;
	}

	// https://url.spec.whatwg.org/#percent-decode
	// Combined with replacing '+' by space (urlencoded parser step 3.4). Doing both in a single
	// pass is equivalent, because a decoded "%2B" must stay '+'.
	static string_t percentDecode(const char *input, size_t length) {
		string_t output;
		output.reserve(length);

		for(size_t i = 0; i < length; i++) {
			const char c = input[i];
			if(c == '+') {
				output += ' ';
				continue;
			}
			if(c == '%' && i + 2 < length) {
				const int hi = URLSearchParams::hexValue(input[i + 1]);
				const int lo = URLSearchParams::hexValue(input[i + 2]);
				if(hi >= 0 && lo >= 0) {
					output += static_cast<char>((hi << 4) | lo);
					i += 2;
					continue;
				}
			}
			output += c;
		}

		return output;
	}

	// Length of the UTF-8 sequence at the start of `s`, following the decoder in
	// https://encoding.spec.whatwg.org/#utf-8-decoder
	// If the sequence is invalid, sets `valid` to false and returns the number of bytes
	// that the decoder replaces with a single U+FFFD.
	static size_t utf8SequenceLength(const char *s, size_t length, bool &valid) {
		const uint8_t lead = static_cast<uint8_t>(s[0]);
		uint8_t lower = 0x80;
		uint8_t upper = 0xBF;
		size_t needed;

		valid = true;
		if(lead <= 0x7F) {
			return 1;
		}
		else if(lead >= 0xC2 && lead <= 0xDF) {
			needed = 1;
		}
		else if(lead >= 0xE0 && lead <= 0xEF) {
			if(lead == 0xE0) lower = 0xA0;
			if(lead == 0xED) upper = 0x9F;
			needed = 2;
		}
		else if(lead >= 0xF0 && lead <= 0xF4) {
			if(lead == 0xF0) lower = 0x90;
			if(lead == 0xF4) upper = 0x8F;
			needed = 3;
		}
		else {
			valid = false;
			return 1;
		}

		for(size_t i = 1; i <= needed; i++) {
			if(i >= length) {
				valid = false;
				return i;
			}
			const uint8_t byt = static_cast<uint8_t>(s[i]);
			if(byt < lower || byt > upper) {
				// the offending byte is not consumed, it starts the next sequence
				valid = false;
				return i;
			}
			lower = 0x80;
			upper = 0xBF;
		}
		return needed + 1;
	}

	// Converts a byte string to a well-formed UTF-8 string (UTF-8 decode without BOM,
	// then encode again): every invalid sequence is replaced with U+FFFD.
	static string_t toUSVString(const string_t &input) {
		const char *s = input.c_str();
		const size_t length = input.length();

		// fast path: input is already well-formed
		size_t i = 0;
		bool valid = true;
		while(i < length) {
			const size_t n = URLSearchParams::utf8SequenceLength(s + i, length - i, valid);
			if(!valid) {
				break;
			}
			i += n;
		}
		if(valid) {
			return input;
		}

		string_t output(s, i);
		output.reserve(length + 8);
		while(i < length) {
			const size_t n = URLSearchParams::utf8SequenceLength(s + i, length - i, valid);
			if(valid) {
				str::append(output, s + i, n);
			}
			else {
				output += "\xEF\xBF\xBD"; // U+FFFD
			}
			i += n;
		}
		return output;
	}

	// Compares two well-formed UTF-8 strings by their UTF-16 code units.
	// UTF-8 byte order equals code point order, which differs from UTF-16 code unit order only
	// between U+E000..U+FFFF (lead byte 0xEE/0xEF) and U+10000.. (lead byte 0xF0..0xF4, surrogates
	// in UTF-16). Both strings share the prefix before the first differing byte, so that byte is
	// either a lead byte in both or a continuation byte in both, and moving 0xEE/0xEF above 0xF4
	// gives the UTF-16 order.
	static bool lessByCodeUnits(const string_t &a, const string_t &b) {
		auto key = [](char c) -> unsigned {
			const uint8_t byt = static_cast<uint8_t>(c);
			return (byt == 0xEE || byt == 0xEF) ? byt + 0x10u : byt;
		};
		const size_t n = std::min(a.length(), b.length());
		for(size_t i = 0; i < n; i++) {
			if(a[i] != b[i]) {
				return key(a[i]) < key(b[i]);
			}
		}
		return a.length() < b.length();
	}

};

} // namespace express

#pragma once

#include "common.h"

#include <vector>

namespace express {

class URLSearchParams {

	std::vector<std::pair<String, String>> list;

  public:

	URLSearchParams() {}

	URLSearchParams(const String &query) {
		this->_parse(query);
	}

	URLSearchParams(const std::vector<std::pair<String, String>> &entries) :
	  list(entries) {}

	size_t size() const {
		return list.size();
	}

	void append(const String &name, const String &value) {
		list.emplace_back(name, value);
		this->_update();
	}

	void delete_(const String &name) {
		std::erase_if(list, [&](const auto &pair) {
			return pair.first == name;
		});
		this->_update();
	}

	void delete_(const String &name, const String &value) {
		std::erase_if(list, [&](const auto &pair) {
			return pair.first == name && pair.second == value;
		});
		this->_update();
	}

	const String &get(const String &name) const {
		auto it = std::find_if(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name;
		});
		if (it != list.end()) {
			return it->second;
		}
		throw std::out_of_range("Key not found");
	}

	String &operator[](const String &name) {
		if(!this->has(name)) {
			this->append(name, "");
		}
		return std::find_if(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name;
		})->second;
	}

	std::vector<String> getAll(const String &name) const {
		std::vector<String> values;
		for (const auto &pair : list) {
			if (pair.first == name) {
				values.push_back(pair.second);
			}
		}
		return values;
	}

	bool has(const String &name) const {
		return std::any_of(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name;
		});
	}

	bool has(const String &name, const String &value) const {
		return std::any_of(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name && pair.second == value;
		});
	}

	std::vector<String> keys() const {
		std::vector<String> keys;
		for (const auto &pair : list) {
			keys.push_back(pair.first);
		}
		return keys;
	}

	std::vector<String> values() const {
		std::vector<String> values;
		for (const auto &pair : list) {
			values.push_back(pair.second);
		}
		return values;
	}

	const std::vector<std::pair<String, String>> &entries() const {
		return list;
	}

	void set(const String &name, const String &value) {
		auto it = std::find_if(list.begin(), list.end(), [&](const auto &pair) {
			return pair.first == name;
		});
		if(it != list.end()) {
			it->second = value;
			list.erase(std::remove_if(list.begin(), list.end(), [&](const auto &pair) {
				return pair.first == name;
			}));
		}
		else {
			this->append(name, value);
		}
		this->_update();
	}

	void sort() {
		std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
			return a.first < b.first;
		});
		this->_update();
	}

	String toString() const {
		return this->_serialize();
	}

  protected:


	void _parse(const String &query) {
	}

	// https://url.spec.whatwg.org/#concept-urlencoded-serializer
	String _serialize() const {
		// step 2
		String output;

		for(const auto &pair : list) {

			String name = URLEncodedByteSerialize(pair.first);
			String value = URLEncodedByteSerialize(pair.second);

			// step 3.4
			if(!output.isEmpty()) {
				output += '&';
			}

			// step 3.5
			output += name + '=' + value;
		}

		// step 4
		return output;
	}

	void _update() {

	}


	// https://url.spec.whatwg.org/#concept-urlencoded-byte-serializer
	static String URLEncodedByteSerialize(const String &input) {
		// step 1
		String output = "";

		// step 2
		// for (size_t i = 0; i < input.length(); i++) {
		// 	uint8_t byt = input[i];
		// 	if (byt == 0x20) {
		// 		output += "+"; // 0x2B
		// 		continue;
		// 	}

		// 	if ([0x2A, 0x2D, 0x2E].indexOf(byt) !== -1) {
		// 		output += String.fromCodePoint(byt);
		// 		continue;
		// 	}

		// 	if (0x30 <= byt && byt <= 0x39) {
		// 		output += String.fromCodePoint(byt);
		// 		continue;
		// 	}

		// 	if (0x41 <= byt && byt <= 0x5A) {
		// 		output += String.fromCodePoint(byt);
		// 		continue;
		// 	}

		// 	if (byt === 0x5F) {
		// 		output += String.fromCodePoint(byt);
		// 		continue;
		// 	}

		// 	if (0x61 <= byt && byt <= 0x7A) {
		// 		output += String.fromCodePoint(byt);
		// 		continue;
		// 	}

		// 	// otherwise
		// 	output += percentEncode(byt);
		// }

		// step 3
		return output;
	}

};

} // namespace express


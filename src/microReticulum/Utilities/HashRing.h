/*
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at:
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 */

#pragma once

#include "Memory.h"

#include <vector>
#include <algorithm>
#include <cstddef>
#include <stdint.h>
#include <string.h>

namespace RNS { namespace Utilities {

	// The most recent packet hashes, in RAM only. When full, a new hash replaces
	// the oldest. The memory is allocated once, so a busy node neither fragments
	// its heap nor writes to flash for each packet. Searches are linear, which
	// for the few hundred entries this is meant for takes microseconds.
	class HashRing {
	public:
		static constexpr size_t HASH_SIZE = 32;

		// Forgets everything held if the size changes
		void set_max_recs(size_t max_recs) {
			if (max_recs == _max_recs) return;
			_max_recs = max_recs;
			_hashes.clear();
			_hashes.shrink_to_fit();
			_count = _next = 0;
		}

		template <typename Hash>
		bool put(const Hash& hash) {
			if (_max_recs == 0) return false;
			uint8_t entry[HASH_SIZE];
			fill(entry, hash);
			if (find(entry) < _count) return true;
			if (_hashes.empty()) _hashes.resize(_max_recs * HASH_SIZE);
			memcpy(&_hashes[_next * HASH_SIZE], entry, HASH_SIZE);
			_next = (_next + 1) % _max_recs;
			if (_count < _max_recs) _count++;
			return true;
		}

		template <typename Hash>
		bool exists(const Hash& hash) const {
			uint8_t entry[HASH_SIZE];
			fill(entry, hash);
			return find(entry) < _count;
		}

		template <typename Hash>
		bool remove(const Hash& hash) {
			uint8_t entry[HASH_SIZE];
			fill(entry, hash);
			size_t at = find(entry);
			if (at >= _count) return false;
			// Close the gap, keeping the rest in order of age
			size_t oldest = _count < _max_recs ? 0 : _next;
			size_t age = (at + _max_recs - oldest) % _max_recs;
			for (size_t i = age; i + 1 < _count; i++) {
				memcpy(slot((oldest + i) % _max_recs), slot((oldest + i + 1) % _max_recs), HASH_SIZE);
			}
			// Start again from slot 0, as a ring that is not full always does
			if (oldest != 0) std::rotate(_hashes.begin(), _hashes.begin() + oldest * HASH_SIZE, _hashes.end());
			_count--;
			_next = _count;
			return true;
		}

		size_t size() const { return _count; }
		void clear() { _count = _next = 0; }

	private:
		uint8_t* slot(size_t i) { return &_hashes[i * HASH_SIZE]; }

		template <typename Hash>
		static void fill(uint8_t* entry, const Hash& hash) {
			size_t n = std::min((size_t)hash.size(), HASH_SIZE);
			if (n) memcpy(entry, hash.data(), n);
			memset(entry + n, 0, HASH_SIZE - n);
		}

		// Its slot, or _count if it is not held. Slots 0 to _count - 1 are in use.
		size_t find(const uint8_t* entry) const {
			for (size_t i = 0; i < _count; i++) {
				if (memcmp(&_hashes[i * HASH_SIZE], entry, HASH_SIZE) == 0) return i;
			}
			return _count;
		}

		std::vector<uint8_t, Memory::ContainerAllocator<uint8_t>> _hashes;
		size_t _max_recs = 0;
		size_t _count = 0;
		size_t _next = 0;	// where the next hash goes; the oldest, once full
	};

}}

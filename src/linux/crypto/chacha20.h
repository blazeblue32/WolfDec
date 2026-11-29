// ChaCha20 as used by newer Wolf RPG archives.
//
// Adapted from UberWolfLib/WolfCrypt/WolfChaCha20.hpp of UberWolf v0.6.4
// (https://github.com/Sinflower/UberWolf), which is based on
// https://github.com/Ginurx/chacha20-c
//
// Copyright (c) 2026 Sinflower. MIT License, see LICENSE.UberWolf in this folder.

#ifndef WOLFDEC_CRYPTO_CHACHA20_H
#define WOLFDEC_CRYPTO_CHACHA20_H

#include <algorithm>
#include <cstdint>

namespace wolfdec::chacha20
{
constexpr int KEY_BYTES = 32;
constexpr int NONCE_BYTES = 12;

inline uint32_t pack4(const uint8_t *bytes)
{
	return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

inline uint32_t rotl32(uint32_t value, int bits)
{
	return (value << bits) | (value >> (32 - bits));
}

inline void quarterRound(uint32_t *x, int a, int b, int c, int d)
{
	x[a] += x[b];
	x[d] = rotl32(x[d] ^ x[a], 16);
	x[c] += x[d];
	x[b] = rotl32(x[b] ^ x[c], 12);
	x[a] += x[b];
	x[d] = rotl32(x[d] ^ x[a], 8);
	x[c] += x[d];
	x[b] = rotl32(x[b] ^ x[c], 7);
}

// XORs `length` bytes with the key stream, starting `position` bytes into it.
// As in the original, the block counter starts at 1 and the position is 32 bit.
inline void crypt(const uint8_t *key, const uint8_t *nonce, uint32_t position, uint8_t *data, uint64_t length)
{
	static const uint8_t magic[] = "expand 32-byte k";

	uint32_t state[16];
	for (int i = 0; i < 4; i++) state[i] = pack4(magic + i * 4);
	for (int i = 0; i < 8; i++) state[4 + i] = pack4(key + i * 4);
	state[12] = 1 + position / 64;
	for (int i = 0; i < 3; i++) state[13 + i] = pack4(nonce + i * 4);

	uint64_t offset = position % 64;

	for (uint64_t done = 0; done < length;)
	{
		uint32_t block[16];
		for (int i = 0; i < 16; i++) block[i] = state[i];

		for (int i = 0; i < 10; i++)
		{
			quarterRound(block, 0, 4, 8, 12);
			quarterRound(block, 1, 5, 9, 13);
			quarterRound(block, 2, 6, 10, 14);
			quarterRound(block, 3, 7, 11, 15);
			quarterRound(block, 0, 5, 10, 15);
			quarterRound(block, 1, 6, 11, 12);
			quarterRound(block, 2, 7, 8, 13);
			quarterRound(block, 3, 4, 9, 14);
		}

		for (int i = 0; i < 16; i++) block[i] += state[i];
		if (++state[12] == 0) state[13]++;

		const uint8_t *stream = reinterpret_cast<const uint8_t *>(block);
		const uint64_t steps = std::min<uint64_t>(64 - offset, length - done);
		for (uint64_t i = 0; i < steps; i++) data[done + i] ^= stream[offset + i];

		done += steps;
		offset = 0;
	}
}
} // namespace wolfdec::chacha20

#endif

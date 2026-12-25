#include "app.h"

static const u32 K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
#define R(x, n) ((x) >> (n) | (x) << (32 - (n)))

static void block(u32 h[8], const u8 *p)
{
	u32 w[64], s[8];
	for (int i = 0; i < 16; i++)
		w[i] = (u32)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
	for (int i = 16; i < 64; i++)
		w[i] = w[i - 16] + w[i - 7] + (R(w[i - 15], 7) ^ R(w[i - 15], 18) ^ w[i - 15] >> 3) + (R(w[i - 2], 17) ^ R(w[i - 2], 19) ^ w[i - 2] >> 10);
	memcpy(s, h, 32);
	for (int i = 0; i < 64; i++) {
		u32 a = s[7] + (R(s[4], 6) ^ R(s[4], 11) ^ R(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
		u32 b = (R(s[0], 2) ^ R(s[0], 13) ^ R(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
		memmove(s + 1, s, 28);
		s[4] += a;
		s[0] = a + b;
	}
	for (int i = 0; i < 8; i++)
		h[i] += s[i];
}

/* Both parts fit in one buffer here: a 64-byte pad and a short message. */
static void sha(const u8 *pad, const u8 *m, u32 n, u8 out[32])
{
	u32 h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	u8 last[128] = { 0 };
	u64 bits = (u64)(64 + n) * 8;
	block(h, pad);
	while (n >= 64) {
		block(h, m);
		m += 64;
		n -= 64;
	}
	memcpy(last, m, n);
	last[n] = 0x80;
	u32 size = n < 56 ? 64 : 128;
	for (int i = 0; i < 8; i++)
		last[size - 1 - i] = bits >> (i * 8);
	block(h, last);
	if (size == 128)
		block(h, last + 64);
	for (int i = 0; i < 32; i++)
		out[i] = h[i / 4] >> (24 - i % 4 * 8);
}

void hmac_hex(const char *key, const char *text, char out[65])
{
	u8 in[64], ex[64], d[32];
	u32 n = strlen(key);
	for (u32 i = 0; i < 64; i++) {
		u8 k = i < n ? key[i] : 0; /* keys here are never longer than 64 */
		in[i] = k ^ 0x36;
		ex[i] = k ^ 0x5c;
	}
	sha(in, (const u8 *)text, strlen(text), d);
	sha(ex, d, 32, d);
	for (int i = 0; i < 32; i++)
		sprintf(out + i * 2, "%02x", d[i]);
}

u32 crc32_of(u32 c, const void *data, u32 size)
{
	static u32 t[256];
	if (!t[1])
		for (u32 i = 0; i < 256; i++) {
			u32 v = i;
			for (int k = 0; k < 8; k++)
				v = v & 1 ? 0xEDB88320u ^ v >> 1 : v >> 1;
			t[i] = v;
		}
	c = ~c;
	for (const u8 *p = data; size--; p++)
		c = t[(c ^ *p) & 255] ^ c >> 8;
	return ~c;
}

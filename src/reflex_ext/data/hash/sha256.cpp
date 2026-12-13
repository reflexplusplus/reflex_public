#include "sha256.h"
#include "reflex_ext/data/hash.h"




//
//sha256 impl

#define ROTLEFT(a,b) (((a) << (b)) | ((a) >> (32-(b))))
#define ROTRIGHT(a,b) (((a) >> (b)) | ((a) << (32-(b))))
#define CH(x,y,z) (((x) & (y)) ^ (~(x) & (z)))
#define MAJ(x,y,z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define EP0(x) (ROTRIGHT(x,2) ^ ROTRIGHT(x,13) ^ ROTRIGHT(x,22))
#define EP1(x) (ROTRIGHT(x,6) ^ ROTRIGHT(x,11) ^ ROTRIGHT(x,25))
#define SIG0(x) (ROTRIGHT(x,7) ^ ROTRIGHT(x,18) ^ ((x) >> 3))
#define SIG1(x) (ROTRIGHT(x,17) ^ ROTRIGHT(x,19) ^ ((x) >> 10))

REFLEX_NS(Reflex::Data::Detail)

SHA256State::SHA256State()
	: m_state{ 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 },
	m_total_bytes(0)
{
}

void SHA256State::Update(const Archive::View & bytes)
{
	const UInt tail_size = UInt(m_total_bytes & 63);
	m_total_bytes += bytes.size;

	auto input = bytes.data;
	auto remaining = bytes.size;

	if (tail_size && remaining)
	{
		const UInt fill = 64 - tail_size;

		if (remaining < fill)
		{
			memcpy(m_tail + tail_size, input, remaining);
			return;
		}

		memcpy(m_tail + tail_size, input, fill);
		Transform(m_tail);
		input += fill;
		remaining -= fill;
	}

	while (remaining >= 64)
	{
		Transform(input);
		input += 64;
		remaining -= 64;
	}
	if (remaining) memcpy(m_tail, input, remaining);
}

void SHA256State::Finalize(Archive::Region output)
{
	REFLEX_ASSERT(output.size == 32);

	UInt tail_size = UInt(m_total_bytes & 63);
	m_tail[tail_size++] = 0x80;

	if (tail_size > 56)
	{
		memset(m_tail + tail_size, 0, 64 - tail_size);
		Transform(m_tail);
		tail_size = 0;
	}

	memset(m_tail + tail_size, 0, 56 - tail_size);

	const UInt64 bit_length = m_total_bytes * 8;

	for (UInt i = 0; i < 8; ++i) m_tail[63 - i] = UInt8(bit_length >> (i * 8));

	Transform(m_tail);

	for (UInt i = 0; i < 4; ++i)
	{
		output.data[i] = (m_state[0] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 4] = (m_state[1] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 8] = (m_state[2] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 12] = (m_state[3] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 16] = (m_state[4] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 20] = (m_state[5] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 24] = (m_state[6] >> (24 - i * 8)) & 0x000000ff;
		output.data[i + 28] = (m_state[7] >> (24 - i * 8)) & 0x000000ff;
	}
}

void SHA256State::Transform(const UInt8 * block)
{
	static constexpr UInt32 kConstants[64] =
	{
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
		0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
		0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
		0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
		0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
	};

	UInt32 a, b, c, d, e, f, g, h, i, j, t1, t2, m[64];

	for (i = 0, j = 0; i < 16; ++i, j += 4) m[i] = (UInt32(block[j]) << 24) | (UInt32(block[j + 1]) << 16) | (UInt32(block[j + 2]) << 8) | UInt32(block[j + 3]);

	for (; i < 64; ++i) m[i] = SIG1(m[i - 2]) + m[i - 7] + SIG0(m[i - 15]) + m[i - 16];

	a = m_state[0];
	b = m_state[1];
	c = m_state[2];
	d = m_state[3];
	e = m_state[4];
	f = m_state[5];
	g = m_state[6];
	h = m_state[7];

	for (i = 0; i < 64; ++i)
	{
		t1 = h + EP1(e) + CH(e, f, g) + kConstants[i] + m[i];
		t2 = EP0(a) + MAJ(a, b, c);
		h = g;
		g = f;
		f = e;
		e = d + t1;
		d = c;
		c = b;
		b = a;
		a = t1 + t2;
	}

	m_state[0] += a;
	m_state[1] += b;
	m_state[2] += c;
	m_state[3] += d;
	m_state[4] += e;
	m_state[5] += f;
	m_state[6] += g;
	m_state[7] += h;
}

#undef ROTLEFT
#undef ROTRIGHT
#undef CH
#undef MAJ
#undef EP0
#undef EP1
#undef SIG0
#undef SIG1

REFLEX_END

void Reflex::Data::Detail::SHA256(const Archive::View & data, Archive::Region output)
{
	SHA256State sha256;
	sha256.Update(data);
	sha256.Finalize(output);
}

//Reflex::Data::Archive Reflex::Data::HMAC_SHA256(const Archive::View & in_key, const Archive::View & message)
//{
//	REFLEX_USE(Detail);
//
//	const UInt kSHA256_BlockSize = 64;
//
//	Archive key;
//
//	key.Allocate(Max(kSHA256_BlockSize, in_key.b));
//
//	key = in_key;
//
//	if (key.GetSize() > kSHA256_BlockSize) key = SHA256(in_key);
//
//	while (key.GetSize() < kSHA256_BlockSize) key.Push(0);
//
//	Archive i_key_pad(kSHA256_BlockSize);
//
//	Archive o_key_pad(kSHA256_BlockSize);
//
//	REFLEX_LOOP(idx, kSHA256_BlockSize)
//	{
//		i_key_pad[idx] = key[idx] ^ 0x36;
//
//		o_key_pad[idx] = key[idx] ^ 0x5c;
//	}
//
//	i_key_pad.Append(message);
//
//	o_key_pad.Append(SHA256(i_key_pad));
//
//	return SHA256(o_key_pad);
//}

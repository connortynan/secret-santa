#pragma once

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>

/*
Token layout (raw bytes, shared as hex):

    nonce[8] | encrypted( tag[5] | name[16] | check[4] )

    tag   : "SSyy:" e.g. "SS26:"
    name  : giftee name, '\0'-padded to a fixed 16 bytes (hides name length)
    check : FNV-1a of nonce|tag|name, so typos give WRONG KEY, not garbage

Secrecy comes from holding the token, not from the cipher: anyone holding a
token can decode it. The keystream only keeps the name from being readable
at a glance and makes each token look unrelated to the others.
*/

#define TOKEN_NONCE_LEN 8
#define TOKEN_TAG_LEN   5
#define TOKEN_NAME_LEN  16
#define TOKEN_CHECK_LEN 4
#define TOKEN_PLAIN_LEN (TOKEN_TAG_LEN + TOKEN_NAME_LEN + TOKEN_CHECK_LEN)
#define TOKEN_BYTES     (TOKEN_NONCE_LEN + TOKEN_PLAIN_LEN)
#define TOKEN_HEX_LEN   (2 * TOKEN_BYTES)

static uint64_t splitmix64(uint64_t *state)
{
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

/* XOR buf with a keystream derived from nonce. Applying it twice undoes it. */
static void keystream_xor(unsigned char *buf, size_t len,
                          const unsigned char nonce[TOKEN_NONCE_LEN])
{
    uint64_t state = 0;
    for (int i = 0; i < TOKEN_NONCE_LEN; i++)
    {
        state = (state << 8) | nonce[i];
    }

    uint64_t block = 0;
    for (size_t i = 0; i < len; i++)
    {
        if (i % 8 == 0)
        {
            block = splitmix64(&state);
        }
        buf[i] ^= (unsigned char)(block >> (8 * (i % 8)));
    }
}

/* FNV-1a: any single-byte change always changes the result. */
static uint32_t checksum(const unsigned char *buf, size_t len)
{
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 0; i < len; i++)
    {
        h = (h ^ buf[i]) * 0x01000193u;
    }
    return h;
}

static inline void hex_encode(const unsigned char *in, size_t len, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++)
    {
        out[2 * i]     = digits[in[i] >> 4];
        out[2 * i + 1] = digits[in[i] & 0xF];
    }
    out[2 * len] = '\0';
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)tolower((unsigned char)c);
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Decodes exactly 2*len hex chars. Returns 0 on success, -1 on bad input. */
static inline int hex_decode(const char *in, unsigned char *out, size_t len)
{
    for (size_t i = 0; i < len; i++)
    {
        int hi = hex_value(in[2 * i]);
        if (hi < 0) return -1;
        int lo = hex_value(in[2 * i + 1]);
        if (lo < 0) return -1;
        out[i] = (unsigned char)((hi << 4) | lo);
    }
    return in[2 * len] == '\0' ? 0 : -1;
}

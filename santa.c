#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "crypt.h"

static void wrong_key(void)
{
    fputs("WRONG KEY IDIOT!!\n", stderr);
    exit(67);
}

/* Accepts the key itself or a path to a key file. Returns the hex string. */
static const char *read_key(const char *arg, char *buf, size_t bufsize)
{
    FILE *f = fopen(arg, "r");
    if (f == NULL)
    {
        return arg;
    }
    if (fgets(buf, (int)bufsize, f) == NULL)
    {
        buf[0] = '\0';
    }
    fclose(f);

    size_t len = strlen(buf);
    while (len > 0 && isspace((unsigned char)buf[len - 1]))
    {
        buf[--len] = '\0';
    }
    return buf;
}

/**
Decodes a key made by keygen and prints who you're getting a gift for.
Fails on any key that wasn't made by keygen (including typos).
*/
int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "usage: %s <key or key file>\n", argv[0]);
        return 2;
    }

    char buf[TOKEN_HEX_LEN + 8];
    const char *hex = read_key(argv[1], buf, sizeof buf);

    unsigned char token[TOKEN_BYTES];
    if (hex_decode(hex, token, TOKEN_BYTES) != 0)
    {
        wrong_key();
    }

    unsigned char *plain = token + TOKEN_NONCE_LEN;
    keystream_xor(plain, TOKEN_PLAIN_LEN, token);

    const unsigned char *tag = plain;
    const unsigned char *name = plain + TOKEN_TAG_LEN;
    const unsigned char *c = name + TOKEN_NAME_LEN;
    uint32_t stored = ((uint32_t)c[0] << 24) | ((uint32_t)c[1] << 16) |
                      ((uint32_t)c[2] << 8) | (uint32_t)c[3];

    if (stored != checksum(token, TOKEN_NONCE_LEN + TOKEN_TAG_LEN + TOKEN_NAME_LEN) ||
        tag[0] != 'S' || tag[1] != 'S' || !isdigit(tag[2]) || !isdigit(tag[3]) ||
        tag[4] != ':' || name[0] == '\0')
    {
        wrong_key();
    }

    char giftee[TOKEN_NAME_LEN + 1] = {0};
    memcpy(giftee, name, TOKEN_NAME_LEN);

    printf("Welcome to Secret Santa 20%c%c! Preparing your match", tag[2], tag[3]);
    for (int i = 0; i < 5; i++)
    {
        putc('.', stdout);
        fflush(stdout);
        // sleep(1);
    }
    putc('\n', stdout);

    printf("You must get a gift for %s!\n", giftee);
    printf("I am santa, I will give you a gift!!!!\n");
    return 0;
}

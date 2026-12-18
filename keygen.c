#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "NAME_LIST.h"
#include "crypt.h"

static void random_bytes(void *buf, size_t len)
{
    unsigned char *p = buf;
    while (len > 0)
    {
        ssize_t n = getrandom(p, len, 0);
        if (n < 0)
        {
            if (errno == EINTR) continue;
            perror("getrandom");
            exit(1);
        }
        p += n;
        len -= (size_t)n;
    }
}

/* Uniform in [0, n): rejection sampling avoids modulo bias. */
static uint32_t random_below(uint32_t n)
{
    uint32_t limit = UINT32_MAX - UINT32_MAX % n;
    uint32_t r;
    do
    {
        random_bytes(&r, sizeof r);
    } while (r >= limit);
    return r % n;
}

static void validate_names(void)
{
    if (NUM_NAMES < 2)
    {
        fputs("Need at least 2 names.\n", stderr);
        exit(1);
    }

    for (size_t i = 0; i < NUM_NAMES; i++)
    {
        size_t len = strlen(NAMES[i]);
        if (len == 0 || len > TOKEN_NAME_LEN)
        {
            fprintf(stderr, "Name \"%s\" must be 1-%d characters.\n",
                    NAMES[i], TOKEN_NAME_LEN);
            exit(1);
        }
        for (size_t c = 0; c < len; c++)
        {
            unsigned char ch = (unsigned char)NAMES[i][c];
            if (!isprint(ch) || ch == '/')
            {
                fprintf(stderr, "Name \"%s\" has a bad character.\n", NAMES[i]);
                exit(1);
            }
        }
        for (size_t j = 0; j < i; j++)
        {
            if (strcmp(NAMES[i], NAMES[j]) == 0)
            {
                fprintf(stderr, "Duplicate name \"%s\".\n", NAMES[i]);
                exit(1);
            }
        }
    }
}

static void make_token(const char *tag, const char *giftee, char hex[TOKEN_HEX_LEN + 1])
{
    unsigned char token[TOKEN_BYTES] = {0};
    unsigned char *plain = token + TOKEN_NONCE_LEN;

    random_bytes(token, TOKEN_NONCE_LEN);
    memcpy(plain, tag, TOKEN_TAG_LEN);
    memcpy(plain + TOKEN_TAG_LEN, giftee, strlen(giftee)); // rest stays '\0'

    uint32_t check = checksum(token, TOKEN_NONCE_LEN + TOKEN_TAG_LEN + TOKEN_NAME_LEN);
    unsigned char *c = plain + TOKEN_TAG_LEN + TOKEN_NAME_LEN;
    c[0] = (unsigned char)(check >> 24);
    c[1] = (unsigned char)(check >> 16);
    c[2] = (unsigned char)(check >> 8);
    c[3] = (unsigned char)check;

    keystream_xor(plain, TOKEN_PLAIN_LEN, token);
    hex_encode(token, TOKEN_BYTES, hex);
}

/**
Generates a random secret santa cycle and writes one key file per player to
<outdir>/<name>.key (default outdir: keys). Each key holds that player's
giftee, encrypted; `santa <key>` decodes it. Nothing secret is printed.
*/
int main(int argc, char *argv[])
{
    if (argc > 2)
    {
        fprintf(stderr, "usage: %s [output dir]\n", argv[0]);
        return 2;
    }
    const char *outdir = argc == 2 ? argv[1] : "keys";

    validate_names();

    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    char tag[TOKEN_TAG_LEN + 1];
    snprintf(tag, sizeof tag, "SS%02u:", (unsigned)(local->tm_year % 100));

    // Uniform random single cycle: Fisher-Yates, then each gives to the next.
    size_t order[NUM_NAMES];
    for (size_t i = 0; i < NUM_NAMES; i++)
    {
        order[i] = i;
    }
    for (size_t i = NUM_NAMES - 1; i > 0; i--)
    {
        size_t j = random_below((uint32_t)(i + 1));
        size_t swap = order[i];
        order[i] = order[j];
        order[j] = swap;
    }
    size_t giftee_of[NUM_NAMES];
    for (size_t k = 0; k < NUM_NAMES; k++)
    {
        giftee_of[order[k]] = order[(k + 1) % NUM_NAMES];
    }

    if (mkdir(outdir, 0700) != 0 && errno != EEXIST)
    {
        perror(outdir);
        return 1;
    }

    // Refuse to mix with an earlier run's keys: check everything before writing.
    char path[4096];
    for (size_t i = 0; i < NUM_NAMES; i++)
    {
        snprintf(path, sizeof path, "%s/%s.key", outdir, NAMES[i]);
        if (access(path, F_OK) == 0)
        {
            fprintf(stderr, "%s already exists. Delete old keys first.\n", path);
            return 1;
        }
    }

    // Written in NAMES order (not cycle order) so output and file times leak nothing.
    for (size_t i = 0; i < NUM_NAMES; i++)
    {
        char hex[TOKEN_HEX_LEN + 1];
        make_token(tag, NAMES[giftee_of[i]], hex);

        snprintf(path, sizeof path, "%s/%s.key", outdir, NAMES[i]);
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        FILE *f = fd >= 0 ? fdopen(fd, "w") : NULL;
        if (f == NULL || fprintf(f, "%s\n", hex) < 0 || fclose(f) != 0)
        {
            perror(path);
            return 1;
        }
        printf("wrote %s\n", path);
    }

    printf("\nSend each player their own key file (and the santa program).\n"
           "Don't open them unless you want to spoil it for yourself!\n");
    return 0;
}

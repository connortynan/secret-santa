#include <endian.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include "NAME_LIST.h"
#include "hash.h"

// func(key, berry) -> gifter (authenticated)
int authenticate(unsigned long long key, unsigned int berry);

// func(gifter_idx) -> giftee_id
int match(int gifter, unsigned int berry);

// Needs to undo keygen
int authenticate(unsigned long long key, unsigned int berry)
{
    for(int i = 0; i < NUM_NAMES; i++)
    {
        srand(berry);
        if (hash(i) == key){
            return i;
        }
    }

    fputs("WRONG KEY IDIOT!!\n", stderr);
    exit(-67);
}

int match(int gifter, unsigned int berry)
{
    srand(berry);
    int idxs[NUM_NAMES];

    for (int i = 0; i < NUM_NAMES; i++)
    {
        idxs[i] = i;
    }

    for (int i = NUM_NAMES-1; i >= 1; i--)
    {
        int j = rand() % i;

        int swap = idxs[i];
        idxs[i] = idxs[j];
        idxs[j] = swap;
    }

    // find k s.t. idxs[k] == gifter
    for (int i = 0; i < NUM_NAMES; i++)
    {
        if (idxs[i] == gifter)
        {
            return idxs[(i+1) % (NUM_NAMES)];
        }
    }

    fputs("PANIC\n", stderr);
    exit(-1);
}


/**
Take in a private key and a decoder berry to match to a user, 
fail on unknown key, then generate a one-to-one mapping 
from x->y where x,y are names, x!=y
*/
int main(int argc, char* argv[])
{

    char* endptr;
    unsigned long long key = strtoull(argv[1], &endptr, 10);
    unsigned long berry = strtoul(argv[2], &endptr, 10);

    int gifter_idx = authenticate(key, berry);
    printf("Welcome %s! Preparing your match", NAMES[gifter_idx]);
    for (int i = 0; i < 5; i++)
    {
        putc('.', stdout);
        fflush(stdout);
        // sleep(1);
    }
    putc('\n', stdout);

    int giftee_idx = match(gifter_idx, berry);
    printf("You must get a gift for %s!\n", NAMES[giftee_idx]);

    printf("I am santa, I will give you a gift!!!!\n");
}
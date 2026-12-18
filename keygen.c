#include <stdio.h>
#include <stdlib.h>

#include "NAME_LIST.h"
#include "hash.h"

// p{ir,riv}ate key ... more like pirate token !!! 🤪🤪🤪🤪🤪🤪🤪
// fn(plain idx, berry) -> private key
// s.t. santa.c:authenticate(private key, berry) -> plain_idx
unsigned long long get_key(int idx, unsigned int berry)
{
    srand(berry);
    return hash(idx);
}

/**
Takes a generator seed in argv to generate a private key
for each member in names, plus a public decoder berry that 
allows anybody to decode their key, but not generate anybody 
elses key, even with access to this program
*/
int main(int argc, char* argv[])
{
    char* seed = argv[1];
    char* endptr;
    srand(strtoul(seed, &endptr, 10));

    unsigned int berry = rand();
    printf("PUBLIC BERRY: %u\n", berry);

    for (int i = 0; i < NUM_NAMES; i++)
    {
        printf("%10s: %llu\n", NAMES[i], get_key(i, berry));
    }
}
#pragma once

#include "stdlib.h"

unsigned long long hash(int x)
{
    volatile int r;
    for (int i = 0; i < 2*x+1; i++)
    {
        r = rand();
    }
    (void)r;

    unsigned long long result = 0;
    for (int i = 0; i < (int)(sizeof(unsigned long long) / sizeof(int)); i++)
    {
        result = (result << 32) | rand();
    }

    return result;
}
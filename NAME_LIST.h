#pragma once

#include <stddef.h>

static const char* NAMES[] = 
{
    "Connor",
    "Gannon",
    "Manny",
    "Sam",
    "Tim",
    "Walter",
};

// Names must be 1-16 characters, unique, and contain no '/'.
#define NUM_NAMES (sizeof(NAMES) / sizeof(NAMES[0]))
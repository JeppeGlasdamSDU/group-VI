#pragma once

#include <vector>

// Finder DTMF-tasten i blokken ('0'-'9', 'A'-'D', '*' eller '#').
// Returnerer 0, hvis der ikke er en tydelig DTMF-tone.
char detectDtmf(const std::vector<float>& block, float sampleRate);

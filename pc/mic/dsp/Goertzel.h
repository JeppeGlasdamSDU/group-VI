#pragma once

#include <vector>

// Beregner amplituden (ca. 0.0 - 1.0) af frekvensen freq i blokken.
float goertzel(const std::vector<float>& samples, float freq, float sampleRate);

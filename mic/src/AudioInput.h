#pragma once

#include <vector>

// Optager lyd fra standardmikrofonen og returnerer samples mellem -1.0 og 1.0
std::vector<float> recordAudio(int seconds, int sampleRate);

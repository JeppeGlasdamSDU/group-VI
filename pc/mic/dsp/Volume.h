#pragma once

#include <vector>

// Beregner lydstyrken (RMS, ca. 0.0 - 1.0) af blokken. 0.0 er stilhed.
float volume(const std::vector<float>& block);

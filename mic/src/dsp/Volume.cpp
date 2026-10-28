#include "Volume.h"

#include <cmath>

float volume(const std::vector<float>& block)
{
  if (block.empty())
  {
    return 0.0f;
  }

  // RMS: kvadratroden af gennemsnittet af de kvadrerede samples
  float sum = 0.0f;
  for (size_t n = 0; n < block.size(); n++)
  {
    sum += block[n] * block[n];
  }

  return std::sqrt(sum / block.size());
}

#include "Volume.h"

#include <cmath>

float volume(const std::vector<float> &block)
{
  if (block.empty())
  {
    return 0.0f;
  }

  // RMS: kvadratroden af gennemsnittet af de kvadrerede samples
  // Vi bruger RMS fordi lydbøgler svinger op og ned så nogle er + andre er -, ved et gennemsnit vil du få omrking 0 ligemeget for højt det er
  float sum = 0.0f;
  for (size_t n = 0; n < block.size(); n++)
  {
    sum += block[n] * block[n];
  }

  return std::sqrt(sum / block.size());
}

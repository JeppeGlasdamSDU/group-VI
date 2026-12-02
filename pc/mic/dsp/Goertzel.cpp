#include "Goertzel.h"

#include <cmath>

float goertzel(const std::vector<float>& samples, float freq, float sampleRate)
{
  const float pi = 3.14159265f;
  float coeff = 2.0f * std::cos(2.0f * pi * freq / sampleRate);

  float s1 = 0.0f;
  float s2 = 0.0f;
  for (size_t n = 0; n < samples.size(); n++)
  {
    float s = samples[n] + coeff * s1 - s2;
    s2 = s1;
    s1 = s;
  }


  // da man risikere at s1 og s2 bliver små eller rammer nul i svingern
  //selv om det er en høj tone, skal man omregne det i ifohold til hvor de ligger
  float power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
  if (power < 0.0f)
  {
    power = 0.0f; // kan blive en smule negativ pga. afrunding
  }

  // Omregn til amplitude, så resultatet ikke afhænger af blokstørrelsen
  return std::sqrt(power) / (samples.size() / 2.0f);
}

#include "DtmfDetector.h"
#include "Goertzel.h"

const float rowFreqs[4] = {697, 770, 852, 941};
const float colFreqs[4] = {1209, 1336, 1477, 1633};

const char keys[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}};

// Justér disse, hvis detektionen er for følsom eller ikke følsom nok
const float minAmplitude = 0.01f; // tonen skal mindst være så kraftig
const float minRatio = 2.0f;      // vinderen skal være så mange gange stærkere end de andre

// Finder index (0-3) på den stærkeste frekvens. Returnerer -1, hvis ingen er tydelig nok.
static int strongest(const float amplitudes[4])
{
  // finder den den frekvens med størst amplitude
  int best = 0;
  for (int i = 1; i < 4; i++)
  {
    if (amplitudes[i] > amplitudes[best])
    {
      best = i;
    }
  }

  // for lav
  if (amplitudes[best] < minAmplitude)
  {
    return -1;
  }

  // sørger for at den stærkeste tone er af en hvis størrelse for at kunne sortere det fra støj
  for (int i = 0; i < 4; i++)
  {
    if (i != best && amplitudes[best] < minRatio * amplitudes[i])
    {
      return -1;
    }
  }

  return best;
}

char detectDtmf(const std::vector<float> &block, float sampleRate)
{
  float rowAmps[4];
  float colAmps[4];
  // goertzel finder amplituden for hver frekvens
  for (int i = 0; i < 4; i++)
  {
    rowAmps[i] = goertzel(block, rowFreqs[i], sampleRate);
    colAmps[i] = goertzel(block, colFreqs[i], sampleRate);
  }

  int row = strongest(rowAmps);
  int col = strongest(colAmps);
  if (row < 0 || col < 0)
  {
    return 0;
  }

  return keys[row][col];
}

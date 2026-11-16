#include "DtmfDetector.h"
#include "Goertzel.h"

const char keys[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}};

// Finder index (0-3) på den stærkeste frekvens. Returnerer -1, hvis ingen er tydelig nok.
static int strongest(const float amplitudes[4], float maxAmplitude, float minAmplitude, float minRatio)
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
  // for høj
  if (amplitudes[best] > maxAmplitude)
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

DtmfResult detectDtmf(const std::vector<float> &block, float sampleRate, float maxAmplitude, float minAmplitude, float minRatio)
{
  DtmfResult result;
  for (int i = 0; i < 4; i++)
  {
    result.rowAmps[i] = goertzel(block, rowFreqs[i], sampleRate);
    result.colAmps[i] = goertzel(block, colFreqs[i], sampleRate);
  }

  result.row = strongest(result.rowAmps, maxAmplitude, minAmplitude, minRatio);
  result.col = strongest(result.colAmps, maxAmplitude, minAmplitude, minRatio);
  if (result.row < 0 || result.col < 0)
  {
    return result;   // key = 0, rowAmp/colAmp = 0
  }

  result.key = keys[result.row][result.col];
  result.rowAmp = result.rowAmps[result.row];
  result.colAmp = result.colAmps[result.col];
  return result;
}
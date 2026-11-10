#pragma once

#include <vector>

const float rowFreqs[4] = {697, 770, 852, 941};
const float colFreqs[4] = {1209, 1336, 1477, 1633};

struct DtmfResult
{
  char key = 0;        // tasten, 0 = ingen tone
  float rowAmp = 0.0f; // amplitude af rækketonen
  float colAmp = 0.0f; // amplitude af kolonnetonen

  // Alle mellemresultater, så de kan logges og analyseres
  float rowAmps[4] = {}; // Goertzel-amplitude for hver frekvens i rowFreqs
  float colAmps[4] = {}; // Goertzel-amplitude for hver frekvens i colFreqs
  int row = -1;          // stærkeste række (0-3), eller -1 hvis ingen er tydelig
  int col = -1;          // stærkeste kolonne (0-3), eller -1 hvis ingen er tydelig
};
// Finder DTMF-tasten i blokken ('0'-'9', 'A'-'D', '*' eller '#').
// Returnerer 0, hvis der ikke er en tydelig DTMF-tone.
// minRatio: vinderen skal være så mange gange stærkere end de andre.
DtmfResult detectDtmf(const std::vector<float>& block, float sampleRate, float maxAmplitude, float minAmplitude, float minRatio = 2.0f);

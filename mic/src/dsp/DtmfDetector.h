#pragma once

#include <vector>



struct DtmfResult
{
  char key = 0;        // tasten, 0 = ingen tone
  float rowAmp = 0.0f; // amplitude af rækketonen
  float colAmp = 0.0f; // amplitude af kolonnetonen
};
// Finder DTMF-tasten i blokken ('0'-'9', 'A'-'D', '*' eller '#').
// Returnerer 0, hvis der ikke er en tydelig DTMF-tone.
DtmfResult detectDtmf(const std::vector<float>& block, float sampleRate, float maxAmplitude, float minAmplitude);

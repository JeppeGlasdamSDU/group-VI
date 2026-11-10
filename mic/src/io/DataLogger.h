#pragma once

#include <fstream>
#include <string>

#include "dsp/DtmfDetector.h"

// Skriver én linje pr. blok til en CSV-fil med alle mellemresultater fra detektionen,
// så de kan analyseres i MATLAB. Indstillingerne står øverst som kommentarlinjer med %.
class DataLogger
{
public:
  // Opretter filen. Returnerer false ved fejl.
  bool open(const std::string& path);

  // Skriver en indstilling øverst i filen, f.eks. "% blockSize = 1200".
  // Skal kaldes før den første log().
  void writeSetting(const std::string& name, const std::string& value);

  // Skriver resultaterne for én blok. time er blokkens starttidspunkt i sekunder,
  // minAmplitude/maxAmplitude er de tærskler, der blev brugt (de ændres af kalibreringen),
  // og printed fortæller, om main printede tasten i denne blok.
  // Gør ingenting, hvis filen ikke er åben.
  void log(double time, const DtmfResult& result, float minAmplitude, float maxAmplitude, float volume, bool printed);

private:
  std::ofstream file;
  bool headerWritten = false;
};

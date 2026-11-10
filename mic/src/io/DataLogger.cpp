#include "DataLogger.h"

#include <iostream>

bool DataLogger::open(const std::string& path)
{
  file.open(path);
  if (!file)
  {
    std::cerr << "Kunne ikke oprette " << path << std::endl;
    return false;
  }

  file.precision(8); // nok cifre til at tiden stadig er præcis i lange optagelser
  return true;
}

void DataLogger::writeSetting(const std::string& name, const std::string& value)
{
  if (!file.is_open())
  {
    return;
  }

  file << "% " << name << " = " << value << "\n";
}

void DataLogger::log(double time, const DtmfResult& result, float minAmplitude, float maxAmplitude, float volume, bool printed)
{
  if (!file.is_open())
  {
    return;
  }

  // Kolonnenavnene skrives før den første række, efter indstillingerne
  if (!headerWritten)
  {
    file << "time";
    for (int i = 0; i < 4; i++)
    {
      file << ",amp" << int(rowFreqs[i]);
    }
    for (int i = 0; i < 4; i++)
    {
      file << ",amp" << int(colFreqs[i]);
    }
    file << ",minAmp,maxAmp,volume,row,col,key,printed\n";
    headerWritten = true;
  }

  file << time;
  for (int i = 0; i < 4; i++)
  {
    file << "," << result.rowAmps[i];
  }
  for (int i = 0; i < 4; i++)
  {
    file << "," << result.colAmps[i];
  }

  char key = result.key != 0 ? result.key : '-';
  file << "," << minAmplitude << "," << maxAmplitude << "," << volume << "," << result.row << "," << result.col << "," << key << "," << (printed ? 1 : 0) << "\n";
}

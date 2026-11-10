#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

// Gemmer samples som en mono WAV-fil i 32-bit float, så værdierne er præcis
// de samme, som programmet regnede på.
class WavWriter
{
public:
  ~WavWriter();

  // Opretter filen og skriver en foreløbig header. Returnerer false ved fejl.
  bool open(const std::string& path, int sampleRate);

  // Tilføjer samples til filen. Gør ingenting, hvis filen ikke er åben.
  void write(const std::vector<float>& samples);

  // Skriver de endelige størrelser i headeren og lukker filen. Kaldes også af destruktoren.
  void close();

private:
  std::ofstream file;
  uint32_t numSamples = 0;
};

// Læser en WAV-fil blok for blok, så den kan bruges i stedet for mikrofonen.
// Understøtter 16-bit PCM og 32-bit float. Har filen flere kanaler, bruges kun den første.
class WavReader
{
public:
  // Åbner filen og læser headeren. Returnerer false ved fejl.
  bool open(const std::string& path);

  int getSampleRate() const;

  // Lægger de næste framesPerBuffer samples i block. Returnerer false, når der ikke
  // er en hel blok tilbage (en ufuldstændig sidste blok springes over).
  bool read(std::vector<float>& block, unsigned long framesPerBuffer);

private:
  std::ifstream file;
  int sampleRate = 0;
  int numChannels = 0;
  int bitsPerSample = 0;
  bool isFloat = false;
  uint32_t framesLeft = 0;
};

#include "WavFile.h"

#include <cstring>
#include <iostream>

// WAV gemmer tal som little-endian (mindst betydende byte først). Hjælpefunktionerne
// skriver og læser byte for byte, så koden virker uanset maskinens byte-rækkefølge.
static void writeU16(std::ofstream& file, uint16_t value)
{
  char bytes[2] = {char(value & 0xFF), char((value >> 8) & 0xFF)};
  file.write(bytes, 2);
}

static void writeU32(std::ofstream& file, uint32_t value)
{
  char bytes[4] = {char(value & 0xFF), char((value >> 8) & 0xFF), char((value >> 16) & 0xFF), char((value >> 24) & 0xFF)};
  file.write(bytes, 4);
}

static uint16_t readU16(const unsigned char* bytes)
{
  return uint16_t(bytes[0] | (bytes[1] << 8));
}

static uint32_t readU32(const unsigned char* bytes)
{
  return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}

WavWriter::~WavWriter()
{
  close();
}

bool WavWriter::open(const std::string& path, int sampleRate)
{
  file.open(path, std::ios::binary);
  if (!file)
  {
    std::cerr << "Kunne ikke oprette " << path << std::endl;
    return false;
  }

  // 44 bytes header. Størrelserne er 0 indtil videre og rettes i close(),
  // når vi ved, hvor mange samples der blev skrevet.
  file.write("RIFF", 4);
  writeU32(file, 0);              // størrelse af resten af filen
  file.write("WAVE", 4);

  file.write("fmt ", 4);
  writeU32(file, 16);             // størrelse af fmt-chunken
  writeU16(file, 3);              // format 3 = IEEE float
  writeU16(file, 1);              // 1 kanal (mono)
  writeU32(file, sampleRate);
  writeU32(file, sampleRate * 4); // bytes pr. sekund
  writeU16(file, 4);              // bytes pr. sample
  writeU16(file, 32);             // bits pr. sample

  file.write("data", 4);
  writeU32(file, 0);              // størrelse af lyddata

  numSamples = 0;
  return true;
}

void WavWriter::write(const std::vector<float>& samples)
{
  if (!file.is_open())
  {
    return;
  }

  for (float sample : samples)
  {
    uint32_t bits;
    std::memcpy(&bits, &sample, 4); // floatens rå bits, så den kan skrives som little-endian
    writeU32(file, bits);
  }
  numSamples += samples.size();
}

void WavWriter::close()
{
  if (!file.is_open())
  {
    return;
  }

  uint32_t dataSize = numSamples * 4;
  file.seekp(4);
  writeU32(file, 36 + dataSize);
  file.seekp(40);
  writeU32(file, dataSize);
  file.close();
}

bool WavReader::open(const std::string& path)
{
  file.open(path, std::ios::binary);
  if (!file)
  {
    std::cerr << "Kunne ikke åbne " << path << std::endl;
    return false;
  }

  unsigned char riff[12];
  file.read((char*)riff, 12);
  if (!file || std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0)
  {
    std::cerr << path << " er ikke en WAV-fil" << std::endl;
    return false;
  }

  // Resten af filen består af "chunks": 4 bogstaver, en størrelse og så indholdet.
  // Vi skal bruge "fmt " (formatet) og "data" (selve lyden) og springer resten over.
  int format = 0;
  uint32_t dataSize = 0;
  while (true)
  {
    unsigned char chunkHeader[8];
    file.read((char*)chunkHeader, 8);
    if (!file)
    {
      std::cerr << path << " indeholder ingen lyddata" << std::endl;
      return false;
    }
    uint32_t chunkSize = readU32(chunkHeader + 4);

    if (std::memcmp(chunkHeader, "fmt ", 4) == 0)
    {
      std::vector<unsigned char> fmt(chunkSize);
      file.read((char*)fmt.data(), chunkSize);
      if (!file || chunkSize < 16)
      {
        std::cerr << path << " har en ugyldig fmt-chunk" << std::endl;
        return false;
      }

      format = readU16(&fmt[0]);
      numChannels = readU16(&fmt[2]);
      sampleRate = readU32(&fmt[4]);
      bitsPerSample = readU16(&fmt[14]);

      // WAVE_FORMAT_EXTENSIBLE: det rigtige format står i starten af SubFormat-feltet
      if (format == 0xFFFE && chunkSize >= 26)
      {
        format = readU16(&fmt[24]);
      }

      if (chunkSize % 2 == 1)
      {
        file.ignore(1); // chunks fylder altid et lige antal bytes
      }
    }
    else if (std::memcmp(chunkHeader, "data", 4) == 0)
    {
      dataSize = chunkSize; // filen står nu ved starten af lyddataene
      break;
    }
    else
    {
      file.ignore(chunkSize + chunkSize % 2);
    }
  }

  if (format == 1 && bitsPerSample == 16)
  {
    isFloat = false;
  }
  else if (format == 3 && bitsPerSample == 32)
  {
    isFloat = true;
  }
  else
  {
    std::cerr << path << ": kun 16-bit PCM og 32-bit float WAV understøttes"
              << " (filen har format " << format << " med " << bitsPerSample << " bit)" << std::endl;
    return false;
  }

  framesLeft = dataSize / (numChannels * bitsPerSample / 8);
  return true;
}

int WavReader::getSampleRate() const
{
  return sampleRate;
}

bool WavReader::read(std::vector<float>& block, unsigned long framesPerBuffer)
{
  if (framesLeft < framesPerBuffer)
  {
    return false;
  }

  int bytesPerFrame = numChannels * bitsPerSample / 8;
  std::vector<unsigned char> raw(framesPerBuffer * bytesPerFrame);
  file.read((char*)raw.data(), raw.size());
  if (!file)
  {
    return false;
  }
  framesLeft -= framesPerBuffer;

  block.resize(framesPerBuffer);
  for (unsigned long n = 0; n < framesPerBuffer; n++)
  {
    const unsigned char* bytes = &raw[n * bytesPerFrame]; // første kanal i frame n

    if (isFloat)
    {
      uint32_t bits = readU32(bytes);
      std::memcpy(&block[n], &bits, 4);
    }
    else
    {
      // 16-bit er heltal fra -32768 til 32767. Skalér til -1.0 - 1.0 ligesom mikrofonen.
      block[n] = int16_t(readU16(bytes)) / 32768.0f;
    }
  }

  return true;
}

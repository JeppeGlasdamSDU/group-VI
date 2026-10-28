#pragma once

#include <portaudio.h>
#include <vector>

// Lydinput-laget: henter blokke af samples fra default-mikrofonen.
class AudioInput
{
public:
  AudioInput(double sampleRate, unsigned long framesPerBuffer);
  ~AudioInput();

  // Starter PortAudio og åbner mikrofonen. Returnerer false ved fejl.
  bool start();

  // Venter på næste blok og lægger den i block. Returnerer false ved fejl.
  bool read(std::vector<float>& block);

private:
  double sampleRate;
  unsigned long framesPerBuffer;
  PaStream* stream = nullptr;
};

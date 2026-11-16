#pragma once

#include <portaudio.h>
#include <vector>

// Lydinput-laget: henter blokke af samples fra default-mikrofonen.
class AudioInput
{
public:
  AudioInput(double sampleRate, unsigned long framesPerBuffer);
  ~AudioInput();

  // Starter PortAudio og åbner mikrofonen. Efter stop() starter den bare optagelsen igen.
  // Returnerer false ved fejl.
  bool start();

  // Stopper optagelsen, fx mens vi selv taler, så vi ikke hører vores egne toner.
  bool stop();

  // Venter på næste blok og lægger den i block. Returnerer false ved fejl.
  bool read(std::vector<float>& block);

private:
  double sampleRate;
  unsigned long framesPerBuffer;
  PaStream* stream = nullptr;
};

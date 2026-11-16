#include "AudioInput.h"

#include <iostream>

AudioInput::AudioInput(double sampleRate, unsigned long framesPerBuffer)
    : sampleRate(sampleRate), framesPerBuffer(framesPerBuffer)
{
}

AudioInput::~AudioInput()
{
  if (stream != nullptr)
  {
    Pa_StopStream(stream);
    Pa_CloseStream(stream);
  }
  Pa_Terminate();
}

bool AudioInput::start()
{
  // Allerede åbnet (efter stop()) -> start bare optagelsen igen
  if (stream != nullptr)
  {
    PaError err = Pa_StartStream(stream);
    if (err != paNoError)
    {
      std::cerr << "Pa_StartStream fejlede: " << Pa_GetErrorText(err) << std::endl;
      return false;
    }
    return true;
  }

  PaError err = Pa_Initialize();
  if (err != paNoError)
  {
    std::cerr << "Pa_Initialize fejlede: " << Pa_GetErrorText(err) << std::endl;
    return false;
  }

  // 1 input-kanal (mono), 0 output-kanaler, float-samples mellem -1.0 og 1.0.
  // nullptr som callback betyder blocking: vi henter selv data med Pa_ReadStream.
  err = Pa_OpenDefaultStream(&stream, 1, 0, paFloat32, sampleRate, framesPerBuffer, nullptr, nullptr); // starter lytning
  if (err != paNoError)
  {
    std::cerr << "Pa_OpenDefaultStream fejlede: " << Pa_GetErrorText(err) << std::endl;
    return false;
  }

  err = Pa_StartStream(stream);
  if (err != paNoError)
  {
    std::cerr << "Pa_StartStream fejlede: " << Pa_GetErrorText(err) << std::endl;
    return false;
  }

  return true;
}

bool AudioInput::stop()
{
  if (stream == nullptr)
  {
    return false;
  }

  PaError err = Pa_StopStream(stream);
  if (err != paNoError)
  {
    std::cerr << "Pa_StopStream fejlede: " << Pa_GetErrorText(err) << std::endl;
    return false;
  }
  return true;
}

bool AudioInput::read(std::vector<float> &block)
{
  block.resize(framesPerBuffer); // så block er på størrelse med framesPerBuffer som er det samme som BlockSize

  // skriver det data som stream'en har ind i block. block.data() giver det første element i vector. Fordi PortAudio er et C bib.
  PaError err = Pa_ReadStream(stream, block.data(), framesPerBuffer);

  // paInputOverflowed betyder bare, at vi har mistet lidt lyd - ikke en fatal fejl
  if (err != paNoError && err != paInputOverflowed)
  {
    std::cerr << "Pa_ReadStream fejlede: " << Pa_GetErrorText(err) << std::endl;
    return false;
  }

  return true;
}

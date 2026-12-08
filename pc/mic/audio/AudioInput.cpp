#include "AudioInput.h"

#include <iostream>
#ifdef _WIN32
#include <pa_win_wasapi.h>
#endif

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

  // Vælg mikrofon. På Windows bruger vi WASAPI (det moderne lyd-API),
  // fordi standard-API'et MME kan give "There is no driver installed" ved læsning.
  PaDeviceIndex device = Pa_GetDefaultInputDevice();
  const void *hostSpecific = nullptr;
#ifdef _WIN32
  PaWasapiStreamInfo wasapiInfo = {};
  PaHostApiIndex wasapi = Pa_HostApiTypeIdToHostApiIndex(paWASAPI);
  if (wasapi >= 0 && Pa_GetHostApiInfo(wasapi)->defaultInputDevice != paNoDevice)
  {
    device = Pa_GetHostApiInfo(wasapi)->defaultInputDevice;
    wasapiInfo.size = sizeof(PaWasapiStreamInfo);
    wasapiInfo.hostApiType = paWASAPI;
    wasapiInfo.version = 1;
    wasapiInfo.flags = paWinWasapiAutoConvert; // lad Windows omsætte samplerate/kanaler hvis mikrofonen kører anderledes
    wasapiInfo.streamOption = eStreamOptionRaw; // rå lyd: ingen støjfjernelse/AGC fra Windows, som ellers fjerner DTMF-toner
    hostSpecific = &wasapiInfo;
  }
#endif
  if (device == paNoDevice)
  {
    std::cerr << "Ingen mikrofon fundet" << std::endl;
    return false;
  }
  std::cout << "Mikrofon: " << Pa_GetDeviceInfo(device)->name
            << " (" << Pa_GetHostApiInfo(Pa_GetDeviceInfo(device)->hostApi)->name << ")" << std::endl;

  // 1 input-kanal (mono), float-samples mellem -1.0 og 1.0.
  PaStreamParameters input = {};
  input.device = device;
  input.channelCount = 1;
  input.sampleFormat = paFloat32;
  input.suggestedLatency = Pa_GetDeviceInfo(device)->defaultLowInputLatency;
  input.hostApiSpecificStreamInfo = const_cast<void *>(hostSpecific);

  // nullptr som callback betyder blocking: vi henter selv data med Pa_ReadStream.
  err = Pa_OpenStream(&stream, &input, nullptr, sampleRate, framesPerBuffer, paClipOff, nullptr, nullptr);
  if (err != paNoError)
  {
    std::cerr << "Pa_OpenStream fejlede: " << Pa_GetErrorText(err) << std::endl;
    stream = nullptr;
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
    if (err == paUnanticipatedHostError)
    {
      // Windows' egen fejlbesked - fortæller hvad der faktisk gik galt
      const PaHostErrorInfo *info = Pa_GetLastHostErrorInfo();
      std::cerr << "  Host-fejl " << info->errorCode << ": " << info->errorText << std::endl;
    }
    return false;
  }

  return true;
}

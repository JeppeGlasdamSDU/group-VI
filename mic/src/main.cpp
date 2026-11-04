#include <iostream>
#include <vector>

#include "audio/AudioInput.h"
#include "dsp/DtmfDetector.h"
#include "dsp/Volume.h"
#include "../../controls/decoder.h"

int main()
{
  const double sampleRate = 48000.0f;   // tager en "prøve" fra mikrofonens anolog signal 48000 gange i sekundet
  const unsigned long blockSize = 1200; // 25 ms pr. blok -> 40 Hz frekvensopløsning

  AudioInput mic(sampleRate, blockSize);
  if (!mic.start())
  {
    return 1;
  }

  std::cout << "Lytter efter DTMF-toner... (Ctrl+C for at stoppe)" << std::endl;

  std::vector<float> block;
  char lastKey = 0;    // tasten fundet i forrige blok
  char printedKey = 0; // den tast vi sidst har printet
  decoder d;
  std::vector<char> besked;
  while (mic.read(block))
  {
    char key = detectDtmf(block, sampleRate);

    // Kræv samme tast i 2 blokke i træk, og print kun én gang pr. tryk
    if (key != 0 && key == lastKey && key != printedKey)
    {
      std::cout << "Tast: " << key << "  (volumen: " << volume(block) << ")" << std::endl;
      printedKey = key;
      if (key == '*')
      {
        besked.clear();
      }
      besked.push_back(key);

      if (key == '#')
      {
        if(d.valid(besked))
        {
          std::vector<int> code = d.decod(besked);
          std::cout << "Commando: " << code[0] << "  Data: " << code[1] << std::endl;
        }
        else
        {
            std::cout << "Fejl i kontrolciffer" << std::endl;
        }
      }
      
    }

    if (key == 0)
    {
      printedKey = 0;
    }

    lastKey = key;
  }

  return 0;
}

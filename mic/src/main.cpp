#include <iostream>
#include <vector>
#include <algorithm>
#include "audio/AudioInput.h"
#include "dsp/DtmfDetector.h"
#include "dsp/Volume.h"
#include "../../controls/decoder.h"



  decoder d;
  std::vector<char> besked;
  std::vector<char> calibringD;
  std::vector<double> calibringamp2;
  std::vector<double> calibringamp1;
  int reset = 0;
  float max = 1.0f;
  float min = 0.01f;

  std::string state = "idle";
void calibation()
  {
    double number = 0;
    std::vector<double> avage = {};
    for (int i = 0; i < calibringamp1.size() ; i++)
    {
      number = (calibringamp2 [i] + calibringamp1[i]) / 2;
      avage.push_back(number);
    }
    std::sort(avage.begin(), avage.end());
    double median = avage[avage.size() / 2];
    min = 0.5 * median;
    max = 3.0 * median;

    std::cout << "Kalibreret: median " << median<< "  min " << min << "  max " << max << std::endl;
  }

  void listenTOmessege()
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


  // statemahine



  
  while (mic.read(block))
  {
    //en stuct der inholder tonen og ampityden for hver at de to frikvnses ampityde
    DtmfResult r = detectDtmf(block, sampleRate, max, min);
    char key = r.key;

    // Kræv samme tast i 2 blokke i træk, og print kun én gang pr. tryk
    if (key != 0 && key == lastKey && key != printedKey)
    {
      std::cout << "Tast: " << key << "  (volumen: " << volume(block) << ")" << std::endl;
      printedKey = key;

      //kondstions


      //states

      // idle state
      if (state == "idle")
      {
        if (key == '*')
        {
          besked.clear();
          besked.push_back('*');
          state = "message";
        }


        if (key == 'D')
        {
          calibringamp1 = {};
          calibringamp2 = {};
          state = "calibation";
        }
      }
    
    // message state
    else if (state == "message")
    {
      besked.push_back(key);
      if (key == '#')
      {
        listenTOmessege();
        state = "idle";
      }
    }

    // calibation state
    else if (state == "calibation")
    {

      if (key == 'A')
      {
        reset = reset + 1;
      }
      if (reset >= 2)
      {
        reset = 0;
        if (calibringamp2.size() < 5)
        {
          std::cout << "calibation failed";
        }
        else
        {
          calibation();
        }
        state = "idle";
      }
      if (key == 'D')
      {
        calibringamp2.push_back(r.rowAmp);
        calibringamp1.push_back(r.colAmp);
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

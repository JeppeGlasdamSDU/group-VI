#include <iostream>
#include <vector>
#include <algorithm>
#include <string>
#include "mic/audio/AudioInput.h"
#include "mic/dsp/DtmfDetector.h"
#include "mic/dsp/Volume.h"
#include "mic/decoder.h"
#include "speak/Sine.h"
#include "speak/control.h"

const double sampleRate = 48000.0f;   // tager en "prøve" fra mikrofonens anolog signal 48000 gange i sekundet
const unsigned long blockSize = 1200; // 25 ms pr. blok -> 40 Hz frekvensopløsning
const float minRatio = 2.0f;          // vinderen skal være så mange gange stærkere end de andre

// true  = svar med ack (AA) / nack (BB) efter hver modtaget kommando
// false = svar ikke, bare lyt efter næste kommando
// Skal sættes ens i pc/main.cpp og robot/main.cpp
const bool useAck = true;

AudioInput mic(sampleRate, blockSize);
std::vector<float> block;
char lastKey = 0;    // tasten fundet i forrige blok
char printedKey = 0; // den tast vi sidst har printet
int silentBlocks = 0; // antal stille blokke i træk
std::string stringMessage = "";

speek s;
control c;

decoder d;
std::vector<char> besked;
std::vector<double> calibringamp2;
std::vector<double> calibringamp1;
int reset = 0;
float max = 1.0f;
float min = 0.01f;

std::string state = "idle";
std::string bigState = "listen";
int messagestatetus = 0;
char lastSignal = 0; // forrige A/B i idle, så vi kan se AA (ack) eller BB (nack)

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

 std::vector<int> listenTOmessege()
{
  if(d.valid(besked))
  {
    std::vector<int> code = d.decod(besked);
    stringMessage = d.makemessagetostring({code});
    std::cout << "Besked: " << stringMessage << std::endl;

    std::cout << "Commando: " << code[0] << "  Data: " << code[1] << std::endl;
    messagestatetus = 1;
    return code;
  }
  else
  {
    std::cout << "Fejl i kontrolciffer" << std::endl;
     messagestatetus = 0;
     return {};
  }
}

void listen()
{
  mic.read(block);
    //en stuct der inholder tonen og ampityden for hver at de to frikvnses ampityde
    DtmfResult r = detectDtmf(block, sampleRate, max, min, minRatio);
    char key = r.key;

    // Kræv samme tast i 2 blokke i træk, og print kun én gang pr. tryk
    if (key != 0 && key == lastKey && key != printedKey)
    {
      std::cout << "Tast: " << key << "  (volumen: " << volume(block) << ")" << std::endl;
      printedKey = key;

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
          reset = 0;
          calibringamp1 = {};
          calibringamp2 = {};
          state = "calibation";
        }

        // AA = ack, BB = nack. Kræver to ens i træk
        if (key == 'A' || key == 'B')
        {
          if (lastSignal == key)
          {
            std::cout << (key == 'A' ? "ack" : "nack") << std::endl;
            lastSignal = 0;
          }
          else
          {
            lastSignal = key;
          }
        }
        else
        {
          lastSignal = 0;
        }
      }

      // message state
      else if (state == "message")
      {
        besked.push_back(key);
        if (key == '#')
        {
          std::vector<int> code = listenTOmessege();
          if (!useAck)
          {
            state = "idle"; // ingen ack/nack -> bare lyt videre
          }
          else if (code.empty())
          {
            // forkert kontrolciffer -> svar med NACK
            bigState = "speak";
            state = "acknack";
          }
          else
          {
            // rigtig kommando -> svar med ACK
            bigState = "speak";
            state = "acknack";
          }
        }
      }

      // calibation state
      else if (state == "calibation")
      {
        if (key == 'C')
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
      silentBlocks++;
      if (silentBlocks >= 3)
      {
        printedKey = 0;
      }
    }
    else
    {
      silentBlocks = 0;
    }

    lastKey = key;
}
void speak()
{
  // stop mikrofonen, så vi ikke hører vores eget svar
  mic.stop();

  if (state == "acknack")
  {
    // vent til afsenderen er færdig med '#' og har startet sin mikrofon igen
    Pa_Sleep(700);

    if (messagestatetus == 1)
    {
      // ack
      s.talk({'A','A'});
      state = "idle";
      bigState = "listen";
    }
    else
    {
      // nack
      s.talk({'B','B'});
      state = "idle";
      bigState = "listen";
    }
  }

  // færdig med at tale -> tilbage til at lytte
  mic.start();
  lastKey = 0;
  printedKey = 0;
  lastSignal = 0;
  silentBlocks = 0;
  state = "idle";
  bigState = "listen";
}







int main()
{
  if (!mic.start())
  {
    return 1;
  }

  std::cout << "Lytter efter DTMF-toner... (Ctrl+C for at stoppe)" << std::endl;

  while (true)
  {
    if (bigState == "listen")
    {
      listen();
    }
    if (bigState == "speak")
    {
      speak();
    }
  }

  return 0;
}
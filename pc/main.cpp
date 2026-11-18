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

#include <thread>
#include <mutex>
#include <atomic>



std::mutex inputMutex;
std::string inputLine;              // det, brugeren sidst skrev
std::atomic<bool> hasInput(false);  // true, når der er en ny linje

const double sampleRate = 48000.0f;   // tager en "prøve" fra mikrofonens anolog signal 48000 gange i sekundet
const unsigned long blockSize = 1200; // 25 ms pr. blok -> 40 Hz frekvensopløsning
const float minRatio = 2.0f;          // vinderen skal være så mange gange stærkere end de andre

// true  = vent på ack (AA) / nack (BB) fra robotten efter hver kommando
// false = send alle kommandoer lige efter hinanden uden at vente på svar
// Skal sættes ens i pc/main.cpp og robot/main.cpp
const bool useAck = true;
const int pauseBetweenCommands = 1000; // ms pause mellem kommandoer når useAck er false

AudioInput mic(sampleRate, blockSize);
std::vector<float> block;
char lastKey = 0;    // tasten fundet i forrige blok
char printedKey = 0; // den tast vi sidst har printet
int silentBlocks = 0; // antal stille blokke i træk     ← ny linje

speek s;
control c;

decoder d;
std::vector<char> besked;
std::vector<std::vector<std::string>> precommando;
std::vector<std::vector<char>> commando;
std::vector<double> calibringamp2;
std::vector<double> calibringamp1;
int reset = 0;
float max = 1.0f;
float min = 0.01f;

std::string state = "bane";
std::string bigState = "bane";
int messagestatetus = 0;
char lastSignal = 0; // forrige A/B i idle, så vi kan se AA (ack) eller BB (nack)
int tryis = 0;


void readKeyboard()
{
  std::string line;
  while (std::getline(std::cin, line))
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    inputLine = line;
    hasInput = true;
  }
}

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
            if (key == 'A')
            {
              tryis = 0;
              if (!commando.empty())
              {
                commando.erase(commando.begin());   // den kommando er udført
              }

              if (!commando.empty())
              {
                bigState = "speak";                 // send den næste
                state = "sendmessage";
              }
              else
              {
                std::cout << "Faerdig" << std::endl;
              }
            }
            else  // BB
            {
              tryis++;
              if (!commando.empty() && tryis <= 3)
              {
                bigState = "speak";                 // send den samme igen
                state = "sendmessage";
              }
              else
              {
                std::cout << "Giver op" << std::endl;
                commando.clear();
                tryis = 0;
              }
            }
            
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
      s.talk({'A','A','A'});
      state = "idle";
      bigState = "listen";
    }
    else
    {
      // nack
      s.talk({'B','B','B'});
      state = "idle";
      bigState = "listen";
    }
  }
  if (state == "sendmessage")
  {
    if (useAck)
    {
      // send kun den første - resten sendes når robotten svarer AA
      if (!commando.empty())
      {
        s.talk(commando[0]);
      }
    }
    else
    {
      // uden ack: send alle kommandoer i træk
      for (int i = 0; i < commando.size(); i++)
      {
        s.talk(commando[i]);
        Pa_Sleep(pauseBetweenCommands);
      }
      commando.clear();
      std::cout << "Faerdig" << std::endl;
    }

    
    silentBlocks = 0; 
    state = "idle";
    bigState = "listen";
  }


  // færdig med at tale -> tilbage til at lytte
  mic.start();
  lastKey = 0;
  printedKey = 0;
  lastSignal = 0;
  state = "idle";
  bigState = "listen";
}


void bane()
{
  if (state == "bane")
  {
    c.Calibatre();
    precommando = {{"10","145"},{"14","456"},{"01","566"}};
    for (int i = 0; i < precommando.size(); i++)
    {
      commando.push_back(c.package(precommando[i][0], precommando[i][1]));
    }
    bigState = "speak";
    state = "sendmessage";

  }
  
}

int main()
{
  if (!mic.start())
  {
    return 1;
  }
  std::thread keyboard(readKeyboard);
  keyboard.detach();
  std::cout << "Lytter efter DTMF-toner... (Ctrl+C for at stoppe)" << std::endl;

  while (true)
  {
    if (hasInput)                    
    {
      std::string line;
      {
        std::lock_guard<std::mutex> lock(inputMutex);
        line = inputLine;
        hasInput = false;
      }
      std::string cmd = line.substr(0, line.find(' '));
      std::string data = line.find(' ') == std::string::npos ? "0" : line.substr(line.find(' ') + 1);
      
      bigState = "speak";
      state = "sendmessage";
    }
    if (bigState == "listen")
    {
      listen();
    }
    if (bigState == "speak")
    {
      speak();
    }
    if (bigState == "bane")
    {
      bane();
    }
    
  }

  return 0;
}

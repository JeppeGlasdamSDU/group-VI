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
#include <nlohmann/json.hpp>
using json = nlohmann::json;

#include <chrono>

std::mutex inputMutex;
std::string inputLine;              // det, brugeren sidst skrev
std::atomic<bool> hasInput(false);  // true, når der er en ny linje

const double sampleRate = 48000.0f;   // tager en "prøve" fra mikrofonens anolog signal 48000 gange i sekundet
const unsigned long blockSize = 1000; // 25 ms pr. blok -> 40 Hz frekvensopløsning
const float minRatio = 2.0f;          // vinderen skal være så mange gange stærkere end de andre

// true  = vent på ack (AA) / nack (BB) fra robotten efter hver kommando
// false = send alle kommandoer lige efter hinanden uden at vente på svar
// Skal sættes ens i pc/main.cpp og robot/main.cpp
const bool useAck = false;

// Symboler til ack/nack.
// Skal være ens i pc/main.cpp og robot/main.cpp
const char ACK  = 'A';  // 697 + 1633 Hz
const char NACK = 'B';  // 770 + 1633 Hz
const bool debugMic = true; // print mikrofonens lydniveau mens vi venter på ack
const int pauseBetweenCommands = 300; // ms pause mellem kommandoer når useAck er false

AudioInput mic(sampleRate, blockSize);
std::vector<float> block;
char lastKey = 0;    // tasten fundet i forrige blok
char printedKey = 0; // den tast vi sidst har printet
int silentBlocks = 0; // antal stille blokke i træk     ← ny linje
std::string lineGUI;   // den sidste rute fra GUI.py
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
float min = 0.002f;

std::string state = "bane";
std::string bigState = "bane";
int messagestatetus = 0;
char lastSignal = 0; // forrige A/B i idle, så vi kan se AA (ack) eller BB (nack)
int tryis = 0;



// global: hvornår timeren blev startet
std::chrono::steady_clock::time_point timerStart;

// start timeren
void startTimer()
{
  timerStart = std::chrono::steady_clock::now();
}

// hvor mange ms der er gået siden startTimer()
long long elapsedMs()
{
  auto nu = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::milliseconds>(nu - timerStart).count();
}

const long long calibrationTimeoutMs = 3000; // ingen ny tone i 3 s under kalibrering
const long long messageTimeoutMs     = 3000; // fik '*' men aldrig '#'
const long long ackTimeoutMs         = 10000; // intet AA/BB fra robotten (robotten er langsom, så vent 10 s)
bool waitingForAck = false;

// Tjekker alle timeouts. Kaldes i hver runde af while-løkken i main().
void checkTimeouts()
{
  // 1. Kalibrering: tonerne stoppede, før der kom to C'er
  if (state == "calibation" && elapsedMs() > calibrationTimeoutMs)
  {
    std::cout << "Calibation timeout" << std::endl;
    reset = 0;
    state = "idle";
  }

  // 2. Besked: '*' kom, men '#' kom aldrig (fx en tone der blev tabt)
  if (state == "message" && elapsedMs() > messageTimeoutMs)
  {
    std::cout << "Besked timeout - mangler #" << std::endl;
    besked.clear();
    state = "idle";
  }

  // 3. ACK: kommando sendt, men robotten svarede aldrig AA/BB
  if (useAck && waitingForAck && elapsedMs() > ackTimeoutMs)
  {
    waitingForAck = false;
    tryis++;
    if (!commando.empty() && tryis <= 3)
    {
      std::cout << "Intet svar - sender igen" << std::endl;
      bigState = "speak";
      state = "sendmessage";
    }
    else
    {
      std::cout << "Giver op" << std::endl;
      commando.clear();
      tryis = 0;
    }
  }
}




std::vector<std::vector<std::string>> parseCommands(const std::string& line)
{
    return json::parse(line).get<std::vector<std::vector<std::string>>>();
}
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
  min = 0.3 * median;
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


// listen 
void listen()
{
  mic.read(block);
    //en stuct der inholder tonen og ampityden for hver at de to frikvnses ampityde
    DtmfResult r = detectDtmf(block, sampleRate, max, min, minRatio);
    char key = r.key;

    // DEBUG: mens vi venter på ack, print lydniveauet ca. hver 0,5 s (20 blokke á 25 ms),
    // så man kan se at mikrofonen faktisk optager. Sæt debugMic = false for at slå det fra.
    static int debugCounter = 0;
    if (debugMic && waitingForAck && ++debugCounter >= 20)
    {
      debugCounter = 0;
      std::cout << "[lytter] volumen: " << volume(block)
                << "  tast: " << (key ? key : '-') << std::endl;
    }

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
          startTimer(); // timeout hvis '#' aldrig kommer
        }

        if (key == 'D')
        {
          startTimer(); // timeout hvis kalibreringen går i stå
          min = 0.002f;  // tolerante værdier under kalibrering,
          max = 1.0f;    // så gamle grænser ikke filtrerer D'erne fra
          reset = 0;
          calibringamp1 = {};
          calibringamp2 = {};
          state = "calibation";
        }

        // ACK ACK = ack, NACK NACK = nack. Kræver to ens i træk
        if (key == ACK || key == NACK)
        {
          if (lastSignal == key)
          {
            std::cout << (key == ACK ? "ack" : "nack") << std::endl;
            waitingForAck = false; // svar modtaget -> stop ack-timeren
            if (key == ACK)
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
        startTimer(); // ny tone -> start ventetiden forfra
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
        if (key == 'C' || key == 'D')
        {
          startTimer(); // ny tone -> start ventetiden forfra
        }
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


// speak state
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
      s.talk({ACK, ACK, ACK});
      state = "idle";
      bigState = "listen";
    }
    else
    {
      // nack
      s.talk({NACK, NACK, NACK});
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
        Pa_Sleep(700);        // vent til robotten er færdig med AA og lytter igen
        s.talk(commando[0]);
        waitingForAck = true; // vent på AA/BB
        startTimer();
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



// bane state
void bane()
{
  if (state == "bane")
  {
    c.Calibatre();
    commando.clear();
    if (!lineGUI.empty())   // ved start er der ingen rute endnu
    {
      auto precommando = parseCommands(lineGUI);
      for (int i = 0; i < precommando.size(); i++)
      {
        commando.push_back(c.package(precommando[i][0], precommando[i][1]));
      }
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
  startTimer();


  while (true)
  {
    
    if (hasInput)                    
    {
      
      {
        std::lock_guard<std::mutex> lock(inputMutex);
        lineGUI = inputLine;
        hasInput = false;
      }
      bigState = "bane";   // så bane() kører med den nye rute
      state = "bane";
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

    checkTimeouts(); // tjek alle timeouts i hver runde
  }

  return 0;
}

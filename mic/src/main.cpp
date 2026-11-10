#include <iostream>
#include <vector>
#include <algorithm>
#include <csignal>
#include <string>
#include "audio/AudioInput.h"
#include "dsp/DtmfDetector.h"
#include "dsp/Volume.h"
#include "io/DataLogger.h"
#include "io/WavFile.h"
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

// Sættes til 0 af Ctrl+C, så løkken stopper pænt, og WAV/CSV-filerne bliver lukket korrekt
static volatile std::sig_atomic_t running = 1;

static void onCtrlC(int)
{
  running = 0;
}

static void printUsage()
{
  std::cout << "Brug: mic [indstillinger]\n"
            << "  --input FIL.wav   læs lyd fra en WAV-fil i stedet for mikrofonen\n"
            << "  --record FIL.wav  gem den rå lyd (før Goertzel) som WAV\n"
            << "  --log FIL.csv     gem resultaterne pr. blok (efter Goertzel) som CSV\n"
            << "  --block N         samples pr. blok (standard 1200)\n"
            << "  --min-amp X       minAmplitude ved start (standard 0.01)\n"
            << "  --max-amp X       maxAmplitude ved start (standard 1.0)\n"
            << "  --min-ratio X     minRatio (standard 2.0)\n";
}

int main(int argc, char* argv[])
{
  double sampleRate = 48000.0f;   // tager en "prøve" fra mikrofonens anolog signal 48000 gange i sekundet
  unsigned long blockSize = 1200; // 25 ms pr. blok -> 40 Hz frekvensopløsning
  float minRatio = 2.0f;          // vinderen skal være så mange gange stærkere end de andre
  std::string inputPath;
  std::string recordPath;
  std::string logPath;

  // Læs indstillinger fra kommandolinjen, så de kan ændres uden at oversætte igen
  try
  {
    for (int i = 1; i < argc; i++)
    {
      std::string arg = argv[i];
      bool hasValue = i + 1 < argc;

      if (arg == "--input" && hasValue)
      {
        inputPath = argv[++i];
      }
      else if (arg == "--record" && hasValue)
      {
        recordPath = argv[++i];
      }
      else if (arg == "--log" && hasValue)
      {
        logPath = argv[++i];
      }
      else if (arg == "--block" && hasValue)
      {
        blockSize = std::stoul(argv[++i]);
      }
      else if (arg == "--min-amp" && hasValue)
      {
        min = std::stof(argv[++i]);
      }
      else if (arg == "--max-amp" && hasValue)
      {
        max = std::stof(argv[++i]);
      }
      else if (arg == "--min-ratio" && hasValue)
      {
        minRatio = std::stof(argv[++i]);
      }
      else
      {
        printUsage();
        return arg == "--help" ? 0 : 1;
      }
    }
  }
  catch (const std::exception&) // stoul/stof fejler, hvis værdien ikke er et tal
  {
    printUsage();
    return 1;
  }

  // Lyden kommer enten fra en WAV-fil eller fra mikrofonen
  bool useWav = !inputPath.empty();
  WavReader wavIn;
  if (useWav)
  {
    if (!wavIn.open(inputPath))
    {
      return 1;
    }
    sampleRate = wavIn.getSampleRate();
  }

  AudioInput mic(sampleRate, blockSize);
  if (!useWav && !mic.start())
  {
    return 1;
  }

  WavWriter wavOut;
  if (!recordPath.empty() && !wavOut.open(recordPath, int(sampleRate)))
  {
    return 1;
  }

  DataLogger logger;
  if (!logPath.empty())
  {
    if (!logger.open(logPath))
    {
      return 1;
    }
    logger.writeSetting("input", useWav ? inputPath : "mikrofon");
    logger.writeSetting("sampleRate", std::to_string(sampleRate));
    logger.writeSetting("blockSize", std::to_string(blockSize));
    logger.writeSetting("minAmplitude", std::to_string(min));
    logger.writeSetting("maxAmplitude", std::to_string(max));
    logger.writeSetting("minRatio", std::to_string(minRatio));
  }

  std::signal(SIGINT, onCtrlC);

  if (useWav)
  {
    std::cout << "Analyserer " << inputPath << "..." << std::endl;
  }
  else
  {
    std::cout << "Lytter efter DTMF-toner... (Ctrl+C for at stoppe)" << std::endl;
  }

  std::vector<float> block;
  char lastKey = 0;    // tasten fundet i forrige blok
  char printedKey = 0; // den tast vi sidst har printet
  unsigned long blockIndex = 0;


  // statemahine



  
  while (running)
  {
    bool ok = useWav ? wavIn.read(block, blockSize) : mic.read(block);
    if (!ok)
    {
      break;
    }

    double time = double(blockIndex) * blockSize / sampleRate; // blokkens starttidspunkt i sekunder
    blockIndex++;

    wavOut.write(block);

    //en stuct der inholder tonen og ampityden for hver at de to frikvnses ampityde
    DtmfResult r = detectDtmf(block, sampleRate, max, min, minRatio);
    char key = r.key;
    bool printed = false;

    // Tærsklerne der blev brugt i denne blok (kalibreringen nedenfor kan ændre dem)
    float usedMin = min;
    float usedMax = max;

    // Kræv samme tast i 2 blokke i træk, og print kun én gang pr. tryk
    if (key != 0 && key == lastKey && key != printedKey)
    {
      std::cout << "Tast: " << key << "  (volumen: " << volume(block) << ")" << std::endl;
      printedKey = key;
      printed = true;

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
          reset = 0;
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

    logger.log(time, r, usedMin, usedMax, volume(block), printed);
  }

  return 0;
}

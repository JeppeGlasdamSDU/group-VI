/*
 * $Id: paex_sine.c 1752 2011-09-08 03:21:55Z philburk $
 *
 * This program uses the PortAudio Portable Audio Library.
 * For more information see: http://www.portaudio.com/
 * Copyright (c) 1999-2000 Ross Bencina and Phil Burk
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files
 * (the "Software"), to deal in the Software without restriction,
 * including without limitation the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR
 * ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 * CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 * WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 * The text above constitutes the entire PortAudio license; however,
 * the PortAudio community also makes the following non-binding requests:
 *
 * Any person wishing to distribute modifications to the Software is
 * requested to send the modifications to the original developer so that
 * they can be incorporated into the canonical version. It is also
 * requested that these non-binding requests be included along with the
 * license above.
 */

#pragma once

#include <stdio.h>
#include <math.h>
#include <vector>
#include "portaudio.h"
#ifdef _WIN32
#include <pa_win_wasapi.h>
#endif

#define TONE_MS       (80)   // hvor længe hver DTMF-tone spiller (var 500)
#define PAUSE_MS      (50)   // stilhed mellem toner (WASAPI: det der står her, er den rigtige stilhed)
#define LAST_TONE_MS  (2 * TONE_MS) // '#' spiller længere: den sidste tone kan blive skåret af, når lydstrømmen lukkes
#define SAMPLE_RATE   (48000)
#define FRAMES_PER_BUFFER  (64)

#ifndef M_PI
#define M_PI  (3.14159265)
#endif

#define TABLE_SIZE   (200)




class Sine
{
public:

    Sine() : stream(0), left_phase(0), right_phase(0), step1(0), step2(0)
    {
        /* initialise sinusoidal wavetable */
        for( int i=0; i<TABLE_SIZE; i++ )
        {
            sine[i] = (float) sin( ((double)i/(double)TABLE_SIZE) * M_PI * 2. );
        }

        sprintf( message, "No Message" );
    }

    bool open(PaDeviceIndex index)
    {
        PaStreamParameters outputParameters;

        outputParameters.device = index;
        if (outputParameters.device == paNoDevice) {
            return false;
        }

        const PaDeviceInfo* pInfo = Pa_GetDeviceInfo(index);
        if (pInfo != 0)
        {
            printf("Output device name: '%s'\r", pInfo->name);
        }

        outputParameters.channelCount = 2;       /* stereo output */
        outputParameters.sampleFormat = paFloat32; /* 32 bit floating point output */
        outputParameters.suggestedLatency = Pa_GetDeviceInfo( outputParameters.device )->defaultLowOutputLatency;
        outputParameters.hostApiSpecificStreamInfo = NULL;

#ifdef _WIN32
        // Hvis enheden er WASAPI: lad Windows omsætte samplerate/kanaler, hvis højttaleren kører anderledes
        PaWasapiStreamInfo wasapiInfo = {};
        if (Pa_GetHostApiInfo(pInfo->hostApi)->type == paWASAPI)
        {
            wasapiInfo.size = sizeof(PaWasapiStreamInfo);
            wasapiInfo.hostApiType = paWASAPI;
            wasapiInfo.version = 1;
            wasapiInfo.flags = paWinWasapiAutoConvert;
            outputParameters.hostApiSpecificStreamInfo = &wasapiInfo;
        }
#endif

        PaError err = Pa_OpenStream(
            &stream,
            NULL, /* no input */
            &outputParameters,
            SAMPLE_RATE,
            paFramesPerBufferUnspecified,
            paClipOff,      /* we won't output out of range samples so don't bother clipping them */
            &Sine::paCallback,
            this            /* Using 'this' for userData so we can cast to Sine* in paCallback method */
            );

        if (err != paNoError)
        {
            /* Failed to open stream to device !!! */
            return false;
        }

        err = Pa_SetStreamFinishedCallback( stream, &Sine::paStreamFinished );

        if (err != paNoError)
        {
            Pa_CloseStream( stream );
            stream = 0;

            return false;
        }

        return true;
    }

    void setFrequency(double frekvens1, double frekvens2)
    {
        step1 = frekvens1 * TABLE_SIZE / SAMPLE_RATE;
        step2 = frekvens2 * TABLE_SIZE / SAMPLE_RATE;
    }

    bool close()
    {
        if (stream == 0)
            return false;

        PaError err = Pa_CloseStream( stream );
        stream = 0;

        return (err == paNoError);
    }


    bool start()
    {
        if (stream == 0)
            return false;

        PaError err = Pa_StartStream( stream );

        return (err == paNoError);
    }

    bool stop()
    {
        if (stream == 0)
            return false;

        PaError err = Pa_StopStream( stream );

        return (err == paNoError);
    }
    bool dtmfsender(std::vector<char> commands)
    {
        for (int i = 0; i < commands.size(); i++)
        {
            bool pause = false;
            if(i > 0)
            {
                if(commands[i] == commands[i-1])
                {
                    pause = true;
                }
            }
            if(commands[i] == '1'){dtmfplayer(697,1209, pause);}
            if(commands[i] == '2'){dtmfplayer(697,1336, pause);}
            if(commands[i] == '3'){dtmfplayer(697,1477, pause);}
            if(commands[i] == '4'){dtmfplayer(770,1209, pause);}
            if(commands[i] == '5'){dtmfplayer(770,1336, pause);}
            if(commands[i] == '6'){dtmfplayer(770,1477, pause);}
            if(commands[i] == '7'){dtmfplayer(852,1209, pause);}
            if(commands[i] == '8'){dtmfplayer(852,1336, pause);}
            if(commands[i] == '9'){dtmfplayer(852,1477, pause);}
            if(commands[i] == '0'){dtmfplayer(941,1336, pause);}
            if(commands[i] == '*'){dtmfplayer(941,1209, pause);}
            if(commands[i] == '#'){dtmfplayer(941,1477 , pause, LAST_TONE_MS);}
            if(commands[i] == 'A'){dtmfplayer(697,1633, pause);}
            if(commands[i] == 'B'){dtmfplayer(770,1633, pause);}
            if(commands[i] == 'C'){dtmfplayer(852,1633, pause);}
            if(commands[i] == 'D'){dtmfplayer(941,1633, pause);}
        }

        return true;
    }

    bool dtmfplayer(int frikvens1, int frikvens2, bool pause, int toneMs = TONE_MS)
    {
        // stilhed kun før en tone, der er magen til den forrige (fx andet 0 i "00"),
        // så modtageren kan høre, at det er to toner
        if (pause)
        {
            Pa_Sleep( PAUSE_MS );
        }

        setFrequency(frikvens1, frikvens2);
            if (start())
            {
                printf("Play for %d ms.\n", toneMs );
                Pa_Sleep( toneMs );
                stop();
            }
        return true;

    }
    
private:
    /* The instance callback, where we have access to every method/variable in object of class Sine */
    int paCallbackMethod(const void *inputBuffer, void *outputBuffer,
        unsigned long framesPerBuffer,
        const PaStreamCallbackTimeInfo* timeInfo,
        PaStreamCallbackFlags statusFlags)
    {
        float *out = (float*)outputBuffer;
        unsigned long i;

        (void) timeInfo; /* Prevent unused variable warnings. */
        (void) statusFlags;
        (void) inputBuffer;

        for( i=0; i<framesPerBuffer; i++ )
        {
            float s = 0.5f * (sine[(int)left_phase] + sine[(int)right_phase]); /*de to toner lægges sammen*/

            *out++ = s; /* left */
            *out++ = s;  /* right */
            left_phase += step1;
            if( left_phase >= TABLE_SIZE ) left_phase -= TABLE_SIZE;
            right_phase += step2; /* higher pitch so we can distinguish left and right. */
            if( right_phase >= TABLE_SIZE ) right_phase -= TABLE_SIZE;
        }

        return paContinue;

    }

    /* This routine will be called by the PortAudio engine when audio is needed.
    ** It may called at interrupt level on some machines so don't do anything
    ** that could mess up the system like calling malloc() or free().
    */
    static int paCallback( const void *inputBuffer, void *outputBuffer,
        unsigned long framesPerBuffer,
        const PaStreamCallbackTimeInfo* timeInfo,
        PaStreamCallbackFlags statusFlags,
        void *userData )
    {
        /* Here we cast userData to Sine* type so we can call the instance method paCallbackMethod, we can do that since
           we called Pa_OpenStream with 'this' for userData */
        return ((Sine*)userData)->paCallbackMethod(inputBuffer, outputBuffer,
            framesPerBuffer,
            timeInfo,
            statusFlags);
    }


    void paStreamFinishedMethod()
    {
        printf( "Stream Completed: %s\n", message );
    }

    /*
     * This routine is called by portaudio when playback is done.
     */
    static void paStreamFinished(void* userData)
    {
        return ((Sine*)userData)->paStreamFinishedMethod();
    }

    PaStream *stream;
    float sine[TABLE_SIZE];
    double left_phase;
    double right_phase;
    char message[20];
    double step1;
    double step2;
};

class ScopedPaHandler
{
public:
    ScopedPaHandler()
        : _result(Pa_Initialize())
    {
    }
    ~ScopedPaHandler()
    {
        if (_result == paNoError)
        {
            Pa_Terminate();
        }
    }

    PaError result() const { return _result; }

private:
    PaError _result;
};

class speek

{
private:
    ScopedPaHandler paInit;
    Sine sine;
    
public:
    speek
    (/* args */){};
    ~speek
    (){};
    bool talk(std::vector<char> dtmf)
    {
        PaDeviceIndex device = Pa_GetDefaultOutputDevice();   // MME (fallback)
#ifdef _WIN32
        PaHostApiIndex wasapi = Pa_HostApiTypeIdToHostApiIndex(paWASAPI);
        if (wasapi >= 0 && Pa_GetHostApiInfo(wasapi)->defaultOutputDevice != paNoDevice)
        {
            device = Pa_GetHostApiInfo(wasapi)->defaultOutputDevice;  // WASAPI: ~3 ms i stedet for ~90 ms
        }
#endif
        if (sine.open(device))
            {

            // sine.dtmfsender({'1','2','3','4','5','6','7','8','9','0'});
                
                sine.dtmfsender(dtmf);
                sine.close();
            }
            return paNoError;
    }
};




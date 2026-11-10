#include <stdio.h>
#include <vector>
#include <iostream>

#include "../mic/src/audio/AudioInput.h"
#include "../mic/src/dsp/DtmfDetector.h"
#include "../mic/src/dsp/Goertzel.h"
#include "../mic/src/dsp/Volume.h"
#include "../speaker/Sine.h"
#include "../controls/control.h"

int main()
{
    speek s;
    control c;
    
   // c.package("11", "1592058");
    //s.talk( c.package("11", "159205897"));
    //s.talk( c.package("01", "123456789"));
    c.Calibatre();
    return 0;
}

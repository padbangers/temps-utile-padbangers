# Screensaver preview

Renders the beat counter screensaver with the firmware's own TU_beatcounter.h:

    c++ -std=c++17 -I ../../soft/t_u_REV preview.cpp -o preview && ./preview out.ppm && sips -s format png out.ppm --out out.png

## Outputs page

Uses the firmware's real graphics library (weegfx). It needs a stub `Arduino.h`
(`#include <stdint.h>`, `<stdlib.h>`, `<stdio.h>`, `#define PROGMEM`) and a copy of
`src/weegfx.cpp` with `size_t width)` replaced by `unsigned width)` (64-bit host):

    c++ -std=gnu++17 -Dtypeof=__typeof__ -c -I stub -I ../../soft/t_u_REV/src -I ../../soft/t_u_REV -include stub/Arduino.h weegfx.cpp -o weegfx.o
    c++ -std=gnu++17 -Dtypeof=__typeof__ -I stub -I ../../soft/t_u_REV -include stub/Arduino.h preview_outputs.cpp weegfx.o -o preview_outputs
    ./preview_outputs out.ppm && sips -s format png out.ppm --out out.png

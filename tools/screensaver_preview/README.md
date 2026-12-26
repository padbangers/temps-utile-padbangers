# Screensaver preview

Renders the beat counter screensaver with the firmware's own TU_beatcounter.h:

    c++ -std=c++17 -I ../../soft/t_u_REV preview.cpp -o preview && ./preview out.ppm && sips -s format png out.ppm --out out.png

Animated version (`docs/images/beatcounter.gif`): 4/4 at 120 BPM from bar 7 to bar 9, one frame per quarter of a beat:

    c++ -std=c++17 -I ../../soft/t_u_REV animate.cpp -o animate && mkdir -p frames && ./animate frames
    ffmpeg -framerate 8 -i frames/%03d.ppm -filter_complex "split[a][b];[a]palettegen=max_colors=8[p];[b][p]paletteuse=dither=none" -loop 0 beatcounter.gif

## Outputs page

Uses the firmware's real graphics library (weegfx). It needs a stub `Arduino.h`
(`#include <stdint.h>`, `<stdlib.h>`, `<stdio.h>`, `#define PROGMEM`) and a copy of
`src/weegfx.cpp` with `size_t width)` replaced by `unsigned width)` (64-bit host):

    c++ -std=gnu++17 -Dtypeof=__typeof__ -c -I stub -I ../../soft/t_u_REV/src -I ../../soft/t_u_REV -include stub/Arduino.h weegfx.cpp -o weegfx.o
    c++ -std=gnu++17 -Dtypeof=__typeof__ -I stub -I ../../soft/t_u_REV -include stub/Arduino.h preview_outputs.cpp weegfx.o -o preview_outputs
    ./preview_outputs out.ppm && sips -s format png out.ppm --out out.png

## Tempo page

Same setup as the outputs page; draws the tempo page (title bar, channel squares, counter line, beat circles and phrase boxes):

    c++ -std=gnu++17 -Dtypeof=__typeof__ -I stub -I ../../soft/t_u_REV -include stub/Arduino.h preview_tempo.cpp weegfx.o -o preview_tempo
    ./preview_tempo out.ppm && sips -s format png out.ppm --out out.png

## Noise editor

Same setup as the outputs page:

    c++ -std=gnu++17 -Dtypeof=__typeof__ -I stub -I ../../soft/t_u_REV -include stub/Arduino.h preview_noise_editor.cpp weegfx.o -o preview_noise_editor
    ./preview_noise_editor out.ppm && sips -s format png out.ppm --out out.png

#!/usr/bin/bash
# gcc -O3 main.c perlin.c && time ./a.out && magick -delay 5 +dither -loop 0 image*.ppm +remap output.gif
# gcc -O3 main.c && time ./a.out 
# gcc -g -fsanitize=address main.c && time ./a.out 
# gcc -O3 main.c perlin.c && ./a.out && ffmpeg -framerate 20 -i output/image%05d.ppm output.gif
gcc -O3 main.c perlin.c && ./a.out 
# gcc -fsanitize=address -g main.c perlin.c && ./a.out && ffmpeg -framerate 20 -i image%05d.ppm output.gif
# gcc -fsanitize=address -g main.c perlin.c && ./a.out

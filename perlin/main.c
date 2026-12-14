#include "perlin.h"
#include <stdio.h>

#define w 500
#define h 500
#define frames 100

void landscape(){
  ColourRange land_ranges[3];
  land_ranges[0] = init_range(0x0C3187, 0x0CA9F2, 0.485f, 0.0f);
  land_ranges[1] = init_range(0xEAF518,0xEAF518 , 0.5, 0.0f);
  land_ranges[2] = init_range(0x48F73B,0x0C5C06, 1.0f, 0.0f);
  NoiseColours land_colours = init_colours(land_ranges, 3);

  ColourRange cloud_ranges[2];
  cloud_ranges[0] = init_range(0x000000, 0x000000, 0.6f, 0.0f);
  cloud_ranges[1] = init_range(0x7D7D7D, 0xFFFFFF, 1.0f, 0.0f);
  NoiseColours cloud_colours = init_colours(cloud_ranges, 2);

  NoiseParams land_params = {
    .xOffset = 0,
    .yOffset = 0,
    .octaves = 8,
    .amplitude = 1.0f,
    .frequency = 1.0f/(float)h * 3.0f,
    .gain = 0.5f,
  };

  NoiseParams cloud_params = {
    .xOffset = 0,
    .yOffset = 0,
    .octaves = 8,
    .amplitude = 1.0f,
    .frequency = 1.0f/(float)h * 2.0f,
    .gain = 0.5f,
  };


  for(int i = 0; i < frames; i++){
    cloud_params.xOffset += 6;
    cloud_params.yOffset += 6;
    land_params.xOffset += 2;
    land_params.yOffset += 2;
    Noise land = noise_rgb(w, h, &land_params, &land_colours);
    Noise cloud = noise_rgb(w, h, &cloud_params, &cloud_colours);
    blend_noise(&land, &cloud, &land, 0, 0.7f);
    char name[255];
    sprintf(name, "output/image%05d.ppm", i);
    create_PPM(w, h, land.data, name);
  }
}

int main(){
  u32 height = 100;
  u32 width = 100;
  NoiseParams nparams = {
    .octaves = 1,
    .xOffset = 0,
    .yOffset = 0,
    .gain = 0.5f,
    .frequency = 1.0f / (float)width * 2.0f,
    .amplitude = 1.0f,
  };
  Noise bwNoise = noise(width, height, &nparams);
  create_PGM(width, height, bwNoise.data, "bwnoise.pgm");
  return 0;
}

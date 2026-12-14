#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef float f32;



typedef struct {
  uint32_t w,h;
  uint8_t* data;
} Noise;

typedef struct {
  f32 r;
  f32 g;
  f32 b;
} RGB;

typedef struct {
  f32 r;
  f32 g;
  f32 b;
  f32 a;
} RGBA;

typedef struct {
  RGBA min_colour;
  RGBA max_colour;
  f32 threshold; 
  f32 shininess;
  f32 pad[2];
} ColourRange;

typedef struct {
  ColourRange colour_ranges[10];
  u32 num_colours;
} NoiseColours;

typedef struct {
  u32 octaves;
  f32 xOffset;
  f32 yOffset;
  f32 gain;
  f32 frequency;
  f32 amplitude;
} NoiseParams;


u32* permutation_array();

ColourRange init_range(u32 hexMin, u32 hexMax, f32 threshold, f32 shininess);
NoiseColours init_colours(ColourRange* ranges, u32 num_ranges);

void create_PPM(u32 w, u32 h, u8* data, char* name);
void create_PGM(u32 w, u32 h, u8* data, char* name);

Noise noise(u32 w, u32 h, NoiseParams* params);
Noise noise_rgb(u32 w, u32 h, NoiseParams* params, NoiseColours* colours);
Noise noise_rgba(u32 w, u32 h, NoiseParams* p, NoiseColours* colours);
void blend_noise(Noise* a, Noise* b, Noise* out, u32 threshold, float t);


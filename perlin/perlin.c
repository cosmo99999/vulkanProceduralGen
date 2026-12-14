#include "perlin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void create_PGM(u32 w, u32 h, u8* data, char* name){
  u32 header_size = 50;

  u32 size = w * h + header_size;
  char *buffer = malloc(size);

  snprintf(buffer, 64, "P5\n%u\n%u\n255\n", w, h);

  u32 buffer_pos = strlen(buffer);
  for(int i = 0; i < h; i++){
    for(int j = 0; j < w; j++){
      u8 item = data[i * w + j];
      memcpy(buffer + buffer_pos++, &item, 1);
    }
  }

  FILE* f = fopen(name, "wb");

  fwrite(buffer, 1, size, f);
  fclose(f);
}

void create_PPM(u32 w, u32 h, u8* data, char* name){
  u32 header_size = 50;

  u32 size = w * h * 3 + header_size;
  char *buffer = malloc(size);

  snprintf(buffer, 64, "P6\n%u\n%u\n255\n", w, h);

  u32 buffer_pos = strlen(buffer);

  for(int i = 0; i < h; i++){
    for(int j = 0; j < w; j++){
      u8* item = &data[(i * w + j) * 3];
      memcpy(buffer + buffer_pos, item, 3);
      buffer_pos += 3;
    }
  }

  FILE* f = fopen(name, "wb");
  fwrite(buffer, 1, size, f);
  fclose(f);
}

typedef struct {
  float x;
  float y;
} vec2;

u32 *p;

u32* permutation_array(){
  u32 *permutations = malloc(512 * 4);
  srand(time(NULL));
  for(int i = 0; i < 256; i++){
    permutations[i] = i;
  }
  for(int i = 0; i < 256; i++){
    u32 r = rand() & 255;
    if(r == i)
      continue;
    u32 temp = permutations[i];
    permutations[i] = permutations[r];
    permutations[r] = temp;
  }
  for(int i = 0; i < 256; i++){
    permutations[i + 256] = permutations[i];
  }
  return permutations;
}

float vec2_dot(vec2 a, vec2 b){
  return (a.x * b.x) + (a.y * b.y);
}

float lerp(float a, float b, float x){
  return a + x * (b - a);
}

float fade(float t){
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float grad(u32 hash, float x, float y){
  // printf("%u : %u \n ", hash, hash & 0xE);
  // printf("%u\n", hash);
  switch (hash & 0x7) {
    case 0x0: return  x + y;
    case 0x1: return -x + y;
    case 0x2: return  x - y;
    case 0x3: return -x - y;
    case 0x4: return  x + y;
    case 0x5: return -x + y;
    case 0x6: return  x - y;
    case 0x7: return -x - y;
    default: {
      printf("default\n");
      return 0;
             }
  }
}

float perlin(float x, float y){
  if(p == NULL){
    p = permutation_array();
  }
  u32 xi = (u32)x & 255;
  u32 yi = (u32)y & 255;
  // printf("xi : %d, yi: %d\n", xi, yi);
  // printf("x : %f, y: %f\n", x, y);
  float xf = x-(int)x;
  float yf = y-(int)y;

  // printf("xf : %f, yf : %f\n", xf, yf);
  float u = fade(xf);
  float v = fade(yf);

  // printf("fade x : %f, fade y : %f\n", u, v);
  int aa, ba, ab, bb;

  aa = p[p[xi    ] + yi];
  ba = p[p[xi    ] + yi + 1];
  ab = p[p[xi + 1] + yi];
  bb = p[p[xi + 1] + yi + 1];

  float x1, x2, y1, y2;

  x1 = lerp(grad(aa, xf, yf), grad(ab, xf - 1, yf), u);
  x2 = lerp(grad(ba, xf, yf - 1), grad(bb, xf - 1, yf - 1), u);
  

  float returnVal =  lerp(x1, x2, v);
  return returnVal;
}

float octave_perlin(float x, float y, int octaves, float gain, float frequency){
  float total = 0.0f;
  float amplitude = 1.0f;
  float maxValue = 0;

  for(int i = 0; i < octaves; i++){
    // printf("octave %d, frequency %f amplitude %f \n", i, frequency, amplitude);
    float xf = (float)x * frequency;
    float yf = (float)y * frequency;
    total += perlin(xf, yf) * amplitude;

    maxValue += amplitude;

    amplitude *= gain;
    frequency *= 2.0f;
  }
  return (total/maxValue + 1.0f) / 2.0f;
}

void print_rgb(RGB col){
  printf("r: %f, g: %f b: %f \n", col.r, col.g, col.b);
}

void print_rgba(RGBA col){
  printf("r: %f, g: %f b: %f a: %f\n", col.r, col.g, col.b, col.a);
}

RGBA rgb(u32 hex){
  RGBA r;
  u8 r_int = hex >> 16;
  u8 g_int = hex >> 8;
  u8 b_int = hex;
  r.r = (f32)r_int / 255.0f;
  r.g = (f32)g_int / 255.0f;
  r.b = (f32)b_int / 255.0f;
  r.a = 0.0f;
  // print_rgb(r);
  return r;
}

ColourRange init_range(u32 hexMin, u32 hexMax, f32 threshold, f32 shininess){
  return (ColourRange){
    .min_colour = rgb(hexMin),
    .max_colour = rgb(hexMax),
    .threshold = threshold,
    .shininess = shininess,
  };
}

NoiseColours init_colours(ColourRange* ranges, u32 num_ranges){
  NoiseColours result = {
    .num_colours = num_ranges,
  };
  memcpy(result.colour_ranges, ranges, num_ranges * sizeof(ColourRange));
  return result;
}

RGB blend_rgb(RGB a, RGB b, float t){
  RGB result = {0};
   result.r = lerp(a.r, b.r, t);
   result.g = lerp(a.g, b.g, t);
   result.b = lerp(a.b, b.b, t);

  return result;
}

RGBA blend_rgba(RGBA a, RGBA b, float t){
  RGBA result = {0};
   result.r = lerp(a.r, b.r, t);
   result.g = lerp(a.g, b.g, t);
   result.b = lerp(a.b, b.b, t);
   result.a = lerp(a.a, b.a, t);
  return result;
}

Noise noise(u32 w, u32 h, NoiseParams* p){
  u8* noise = calloc(w*h, 1);

  for(int i = 0; i < h; i++){
    for(int j = 0; j < w; j++){
      float perlinRaw = 
        octave_perlin(i + p->xOffset, j + p->yOffset, p->octaves, p->gain , p->frequency);
      u8 value = (perlinRaw * 255.0f);
      memcpy(&noise[i * w + j], &value, 1); 
      printf("%d %d value : %u\n", i, j, value);
    }
  }
  return (Noise){
    .data = noise,
    .w = w,
    .h = h,
  };
}

RGBA rgba_single(f32 noise, NoiseColours* colours){
  u8 perlinBit = (u8)(noise * 255.0f);
  RGBA colour = {0};
  for(int i = 0; i < colours->num_colours; i++){
    ColourRange* c = &colours->colour_ranges[i];
    if(noise <= c->threshold){
      float t = noise/ c->threshold;
      colour = blend_rgba(c->min_colour, c->max_colour, t);
      break;
    }
  }
  return (RGBA){
    .a = noise,
    .r = colour.r,
    .g = colour.g,
    .b = colour.b,
  };
}

Noise noise_rgb(u32 w, u32 h, NoiseParams* p, NoiseColours* colours){
  Noise result = {
    .data = calloc(w * h * 3, 1),
    .w = w,
    .h = h,
  };
  for(int i = 0; i < h; i++){
    for(int j = 0; j < w; j++){
      float perlinRaw = 
        octave_perlin(i + p->xOffset, j + p->yOffset, p->octaves, p->gain , p->frequency);

      RGB colour = {0};
      for(int i = 0; i < colours->num_colours; i++){
        ColourRange* c = &colours->colour_ranges[i];
        RGB min = {
          .r = c->min_colour.r,
          .b = c->min_colour.b,
          .g = c->min_colour.g,
        };
        RGB max = {
          .r = c->max_colour.r,
          .b = c->max_colour.b,
          .g = c->max_colour.g,
        };
        if(perlinRaw <= c->threshold){
          float t = perlinRaw/ c->threshold;
          colour = blend_rgb(min,max,t);
          break;
        }
      }
      u8 resultData[3];
      resultData[0] = colour.r * 255.0f;
      resultData[1] = colour.g * 255.0f;
      resultData[2] = colour.b * 255.0f;
      memcpy(&result.data[(i * w + j) * 3], &resultData, 3);
    }
  }
  return result;
}

Noise noise_rgba(u32 w, u32 h, NoiseParams* p, NoiseColours* colours){
  Noise result = {
    .data = calloc(w * h * 4, 1),
    .w = w,
    .h = h,
  };
  for(int i = 0; i < h; i++){
    for(int j = 0; j < w; j++){
      float perlinRaw = 
        octave_perlin(i + p->xOffset, j + p->yOffset, p->octaves, p->gain , p->frequency);

      u8 perlinBit = (u8)(perlinRaw * 255.0f);
      RGBA colour = {0};
      for(int i = 0; i < colours->num_colours; i++){
        ColourRange* c = &colours->colour_ranges[i];
        if(perlinRaw <= c->threshold){
          float t = perlinRaw/ c->threshold;
          colour = blend_rgba(c->min_colour, c->max_colour, t);
          break;
        }
      }
      memcpy(&result.data[(i * w + j) * 4], &colour, 3);
      memcpy(&result.data[((i * w + j) * 4) + 3], &perlinBit, 1);
    }
  }
  return result;
}

void blend_noise(Noise* a, Noise* b, Noise* out, u32 threshold, float t){
  for(int i = 0; i < a->h; i++){
    for(int j = 0; j < a->w; j++){
      u32 index = (i * a->h + j) * 3;
      u8 a_colour[4], b_colour[4]; 
      memcpy(&a_colour, &a->data[index], 3);
      memcpy(&b_colour, &b->data[index], 3);
      RGB a_colour_f = {
        .r = (float)a_colour[0] /255.0f,
        .g = (float)a_colour[1] /255.0f,
        .b = (float)a_colour[2] /255.0f,
      };
      RGB b_colour_f = {
        .r = (float)b_colour[0] /255.0f,
        .g = (float)b_colour[1] /255.0f,
        .b = (float)b_colour[2] /255.0f,
      };

      RGB newRgb;
      if(b_colour_f.g > threshold && b_colour_f.b > threshold && b_colour_f.r > threshold){
        newRgb = blend_rgb(a_colour_f, b_colour_f, t);
        u8 newData[3];
        newData[0] = newRgb.r * 255.0f;
        newData[1] = newRgb.g * 255.0f;
        newData[2] = newRgb.b * 255.0f;
        memcpy(&out->data[index], &newData, 3);
      }
    }
  }
}

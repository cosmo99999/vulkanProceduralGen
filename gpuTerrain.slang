static const uint32_t permutations[512]= {
2,199,61,210,213,78,13,246,23,168,65,179,104,57,155,45,28,243,184,224,92,207,202,232,35,105,55,11,87,165,88,234,27,9,94,47,118,29,5,249,100,253,211,1,49,79,254,238,235,20,41,241,32,161,81,252,80,122,208,37,38,83,145,10,111,36,180,106,33,181,231,39,186,74,103,255,15,216,160,56,151,59,192,70,21,96,85,173,48,52,132,97,16,101,174,4,60,54,110,120,137,34,175,214,144,223,119,66,251,215,229,131,71,220,134,158,163,75,130,139,170,115,203,200,169,42,247,7,195,197,26,0,116,127,138,84,157,108,40,242,98,233,44,25,86,89,6,150,113,248,162,46,3,205,62,17,64,72,147,43,63,164,250,154,166,189,245,212,218,117,90,239,24,221,140,217,8,178,67,58,133,51,240,228,112,201,196,167,123,194,177,69,191,128,187,219,126,68,14,226,222,19,209,244,18,76,172,152,107,77,193,159,227,182,190,198,124,73,114,149,102,204,156,82,50,230,185,53,142,206,125,22,95,143,183,188,176,153,148,12,91,136,121,171,93,225,31,109,141,236,129,237,30,135,99,146,2,199,61,210,213,78,13,246,23,168,65,179,104,57,155,45,28,243,184,224,92,207,202,232,35,105,55,11,87,165,88,234,27,9,94,47,118,29,5,249,100,253,211,1,49,79,254,238,235,20,41,241,32,161,81,252,80,122,208,37,38,83,145,10,111,36,180,106,33,181,231,39,186,74,103,255,15,216,160,56,151,59,192,70,21,96,85,173,48,52,132,97,16,101,174,4,60,54,110,120,137,34,175,214,144,223,119,66,251,215,229,131,71,220,134,158,163,75,130,139,170,115,203,200,169,42,247,7,195,197,26,0,116,127,138,84,157,108,40,242,98,233,44,25,86,89,6,150,113,248,162,46,3,205,62,17,64,72,147,43,63,164,250,154,166,189,245,212,218,117,90,239,24,221,140,217,8,178,67,58,133,51,240,228,112,201,196,167,123,194,177,69,191,128,187,219,126,68,14,226,222,19,209,244,18,76,172,152,107,77,193,159,227,182,190,198,124,73,114,149,102,204,156,82,50,230,185,53,142,206,125,22,95,143,183,188,176,153,148,12,91,136,121,171,93,225,31,109,141,236,129,237,30,135,99,146
};


struct RGBA {
  float32_t r;
  float32_t g;
  float32_t b;
  float32_t a;
}

struct ColourRange{
  RGBA min_colour;
  RGBA max_colour;
  float32_t threshold; 
  float32_t shininess; 
};

struct NoiseColours{
  ColourRange colour_ranges[10];
  uint32_t num_colours;
};

struct NoiseParams{
  uint32_t octaves;
  float32_t xOffset;
  float32_t yOffset;
  float32_t gain;
  float32_t frequency;
  float32_t amplitude;
};

float grad(uint32_t hash, float32_t x, float32_t y){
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
      return 0;
             }
  }
}

float fade(float32_t t){
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float perlin(float32_t x, float32_t y, uint32_t p[512]){
  uint32_t xi = (uint32_t)x & 255;
  uint32_t yi = (uint32_t)y & 255;
  float xf = x-(int)x;
  float yf = y-(int)y;
  float u = fade(xf);
  float v = fade(yf);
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

float32_t octave_perlin(float32_t x, float32_t y, int octaves, float32_t gain, float32_t frequency, uint32_t p[512]){
  float32_t total = 0.0f;
  float32_t amplitude = 1.0f;
  float32_t maxValue = 0;

  for(int i = 0; i < octaves; i++){
    float32_t xf = (float32_t)x * frequency;
    float32_t yf = (float32_t)y * frequency;
    total += perlin(xf, yf, p) * amplitude;

    maxValue += amplitude;

    amplitude *= gain;
    frequency *= 2.0f;
  }
  return (total/maxValue + 1.0f) / 2.0f;
}

RGBA blend_rgb(RGBA a, RGBA b, float32_t t){
  RGBA result = {0};

   result.r = lerp(a.r, b.r, t);
   result.g = lerp(a.g, b.g, t);
   result.b = lerp(a.b, b.b, t);
   result.a = lerp(a.a, b.a, t);

  return result;
}

RGBA rgba_single(float32_t noise, NoiseColours colours){
  RGBA colour = {0};
  for(int i = 0; i < colours.num_colours; i++){
    ColourRange c = colours.colour_ranges[i];
    if(noise <= c.threshold){
      float t = noise/ c.threshold;
      colour = blend_rgb(c.min_colour, c.max_colour, t);
      break;
    }
  }
  RGBA result;
  result.a = noise;
  result.b = colour.b;
  result.r = colour.r;
  result.g = colour.g;
  return result;
}

int getColourIndex(float noise, NoiseColours colours){
  for(int i = 0; i < colours.num_colours; i++){
    ColourRange c = colours.colour_ranges[i];
    if(noise <= c.threshold){
      return i;
    }
  }
  return 0;
}
float getPercentage(float noise, NoiseColours colours){
  for(int i = 0; i < colours.num_colours; i++){
    ColourRange c = colours.colour_ranges[i];
    if(noise <= c.threshold){
      return noise/c.threshold;
    }
  }
  return 0.0;
}
float getShininess(float noise, NoiseColours colours){
  for(int i = 0; i < colours.num_colours; i++){
    ColourRange c = colours.colour_ranges[i];
    if(noise <= c.threshold){
      return c.shininess;
    }
  }
  return 0.0;
}

struct UniformBuffer {
    float4x4 model;
    float4x4 view;
    float4x4 proj;
    float32_t deltaTime;
    float3 viewPos;
    float3 lightPos;
    NoiseParams noise_params;
    NoiseColours noise_colours;
};

ConstantBuffer<UniformBuffer> ubo;

struct VSInput {
    float3 inPosition;
    float3 inColor;
    float2 inTexCoord;
};

struct VSOutput
{
    float4 pos : SV_Position;
    float3 fragPos;
    float3 fragColor;
    float shininess;
};

static const float PI = 3.1415926;

[shader("vertex")]
VSOutput vertMain(VSInput input) {
    VSOutput output;
    float32_t noise = octave_perlin(
            (input.inPosition.x + 0.5f),
            (input.inPosition.z + 0.5f) + ubo.deltaTime * 0.1f,
            ubo.noise_params.octaves,
            ubo.noise_params.gain,
            ubo.noise_params.frequency,
            permutations
        );
    RGBA colour = rgba_single(noise, ubo.noise_colours);


    int colourIndex = getColourIndex(noise, ubo.noise_colours);
    float t = getPercentage(noise, ubo.noise_colours);
    input.inPosition.y = clamp(colour.a, 0.5, 1.0);
    if(colourIndex == 0){
      float xpercent = (input.inPosition.x + 0.5) / 2.0;
      float zpercent = (input.inPosition.z + 0.5) / 2.0;
      float both = (xpercent + zpercent) * 0.5;
      float s1 = sin(((both * 2.0 * PI + ubo.deltaTime * 0.8) * 2.0));
      float s2 = sin(((xpercent * 2.0 * PI + ubo.deltaTime * 0.1) * 30.0));
      float s3 = cos(((zpercent * 2.0 * PI + ubo.deltaTime * 0.2) * 15.0));

      float total = s1 + s2 + s3;
      float offset = total/20.0f * (1.0 - t);

      input.inPosition.y += offset;
    }


    output.pos = mul(ubo.proj, mul(ubo.view, mul(ubo.model, float4(input.inPosition, 1.0))));
    output.fragColor = float3(colour.r, colour.g, colour.b);
    output.fragPos = mul(ubo.model, float4(input.inPosition, 1.0)).xyz;
    output.shininess = getShininess(noise, ubo.noise_colours);
    return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET {
  float ambientStrength = 0.2;
  float3 dX = ddx(vertIn.fragPos);
  float3 dY = ddy(vertIn.fragPos);
  float3 normal = normalize(cross(dY,dX));
  float3 lightPos = ubo.lightPos;
  float3 lightCol = {1.0, 1.0, 1.0};
  float3 ambient = ambientStrength * vertIn.fragColor;

  float3 norm = normalize(normal);
  float3 lightDir = normalize(lightPos - vertIn.fragPos);
  float diff = max(dot(norm, lightDir), 0.0);
  float3 diffuse = diff * lightCol;

  float specularStrength = vertIn.shininess;
  float3 viewDir = normalize(ubo.viewPos- vertIn.fragPos);
  float3 reflectDir = reflect(-lightDir, norm);
  float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
  float3 specular = specularStrength * spec * lightCol;

  float3 result = (ambient + diffuse + specular) * vertIn.fragColor;
  return float4(result, 1.0);
}

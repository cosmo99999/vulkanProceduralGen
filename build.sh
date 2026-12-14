#!/usr/bin/bash
if [[ -f .env ]]; then
  set -a
  source .env
  set +a
else
  echo "Couldnt load SLANGCOMPILERPATH from .env"
fi

# gcc -O3 -Wall -o app main.c -lvulkan -lglfw -lm -lstbimage
gcc -fsanitize=address -Wall -g -o app main.c perlin/perlin.c -lvulkan -lglfw -lm -lstbimage
"$SLANGCOMPILERPATH" gpuTerrain.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o slang.spv
# gcc -Wall -O3 -o app main.c perlin/perlin.c -lvulkan -lglfw -lm -lstbimage
# /home/roryc/vulkansdk/1.4.357.1/x86_64/bin/slangc cpuTerrain.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o slang.spv

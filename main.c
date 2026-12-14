#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <vulkan/vulkan_core.h>
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <string.h>
#include "perlin/perlin.h"
#include "camera.h"

#define STB_IMAGE_IMPLEMENTATION
#include "includes/stb_image.h"

#define ROZ_DYNAMIC_ARRAY_IMPLEMENTATION
#include "includes/roz_array.h"

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 960

// const char* MODEL_PATH = "models/viking_room.obj";
// const char* TEXTURE_PATH = "textures/viking_room.png";

const char* MODEL_PATH = "models/skull.obj";
const char* TEXTURE_PATH = "textures/skull.jpg";
#define FRAMES_IN_FLIGHT 2

#ifdef NDEBUG
const bool enableValidationLayers = false;
#else
const bool enableValidationLayers = true;
#endif

void throw(char *msg) {
  printf("%s\n", msg);
  exit(1);
}

char *readFile(const char *filename, size_t *outSize) {
  FILE *file = fopen(filename, "rb"); // "b" = binary, same role as std::ios::binary
  if (file == NULL) {
    throw("failed to open file!\n");
  }

  // seek to end to get size (same trick as ate + tellg)
  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    throw("failed to seek file!\n");
  }

  long fileSize = ftell(file);
  if (fileSize < 0) {
    fclose(file);
    throw("failed to get file size!\n");
  }

  char *buffer = malloc((size_t)fileSize);
  if (buffer == NULL) {
    fclose(file);
    throw("failed to allocate file buffer!\n");
  }

  // seek back to beginning
  fseek(file, 0, SEEK_SET);

  size_t bytesRead = fread(buffer, 1, (size_t)fileSize, file);
  if (bytesRead != (size_t)fileSize) {
    free(buffer);
    fclose(file);
    throw("failed to read entire file!\n");
  }

  fclose(file);

  *outSize = (size_t)fileSize;
  return buffer;
}

typedef struct {
  mat4s model;
  mat4s view;
  mat4s projection;
  f32 deltaTime;
  f32 pad[3];
  f32 viewPos[4];
  f32 lightPos[4];
  _Alignas(16) NoiseParams noise_params;
  _Alignas(16) NoiseColours noise_colours;
} UniformBufferObject;


typedef struct {
  float pos[3];
  float texCoord[2];
  float col[3];
} Vertex;

typedef struct {
  VkVertexInputAttributeDescription *attribs;
  int count;
} Vertex_Attribute_Description_result;

VkVertexInputBindingDescription getVertexBindingDescription() {
  VkVertexInputBindingDescription result = {0};
  result.binding = 0;
  result.stride = sizeof(Vertex);
  result.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
  return result;
}

Vertex_Attribute_Description_result getVertexAtrributeDescription() {
  Vertex_Attribute_Description_result result;
  result.count = 3;

  result.attribs = malloc(sizeof(VkVertexInputAttributeDescription) * result.count);
  VkVertexInputAttributeDescription first = {0};
  first.location = 0;
  first.binding = 0;
  first.format = VK_FORMAT_R32G32B32_SFLOAT;
  first.offset = offsetof(Vertex, pos);

  VkVertexInputAttributeDescription second = {0};
  second.location = 1;
  second.binding = 0;
  second.format = VK_FORMAT_R32G32B32_SFLOAT;
  second.offset = offsetof(Vertex, col);

  VkVertexInputAttributeDescription third = {0};
  third.location = 2;
  third.binding = 0;
  third.format = VK_FORMAT_R32G32_SFLOAT;
  third.offset = offsetof(Vertex, texCoord);

  result.attribs[0] = first;
  result.attribs[1] = second;
  result.attribs[2] = third;
  return result;
}

typedef struct {
  GLFWwindow *window;
  Camera camera;
  VkInstance instance;
  VkPhysicalDevice physicalDevice;
  VkDevice device;
  VkQueue graphicsQueue;
  VkQueue presentQueue;
  VkSurfaceKHR surface;
  VkSwapchainKHR swapChain;
  VkImage *swapChainImages;
  uint32_t swapChainImageCount;
  VkSurfaceFormatKHR swapChainSurfaceFormat;
  VkExtent2D swapChainExtent;
  VkImageView *swapChainImageViews;
  uint32_t swapChainImageViewCount;
  VkDescriptorSetLayout descriptorLayout;
  VkPipelineLayout pipelineLayout;
  VkPipeline graphicsPipeline;
  VkCommandPool commandPool;
  VkCommandBuffer *commandBuffers;
  uint32_t queueIndex;
  VkSemaphore *presentCompleteSemaphore;
  VkSemaphore *renderFinishedSemaphore;
  VkFence *inFlightFences;
  uint32_t frameIndex;
  bool framebufferResized;
  VkBuffer vertexBuffer;
  VkBuffer permutationBuffer;
  VkBuffer *uniformBuffers;
  VkDeviceMemory *uniformBufferMemory;
  uint32_t uniformBuffersCount;
  VkDeviceMemory vertexBufferMemory;
  VkDeviceMemory permutationBufferMemory;
  void **uniformBuffersMapped;
  VkBuffer indexBuffer;
  VkDeviceMemory indexBufferMemory;
  VkDescriptorPool descriptorPool;
  VkDescriptorSet *descriptorSets;
  VkImage depthImage;
  VkDeviceMemory depthImageMemory;
  VkImageView depthImageView;
  float lastTime;
  VkImage textureImage;
  VkDeviceMemory textureImageMemory;
  VkImageView textureImageView;
  VkSampler textureSampler;
  Array vertices;
  Array indices;
} App;

App *app;
RGB clearColour = {0.0f,0.61f,1.0f};

const char *validationLayers[] = {"VK_LAYER_KHRONOS_validation"};
const uint32_t vLayersCount = 1;

const char *requiredDeviceExtension[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
const uint32_t deviceExtensionCount = 1;

typedef struct {
  
} object_t;

bool checkValidationLayerSupport() {
  uint32_t layerCount;
  vkEnumerateInstanceLayerProperties(&layerCount, NULL);

  VkLayerProperties *avaliableLayers = malloc(sizeof(VkLayerProperties) * layerCount);
  VkResult result = vkEnumerateInstanceLayerProperties(&layerCount, avaliableLayers);
  if (result != VK_SUCCESS) {
    throw("failed to get validation layers from enumerate instance layer properties\n");
  }

  for (int i = 0; i < vLayersCount; i++) {
    const char *layerName = validationLayers[i];
    bool layerFound = false;

    for (int j = 0; j < layerCount; j++) {
      const char *layerPropName = avaliableLayers[j].layerName;
      printf("%s, %s\n", layerName, layerPropName);
      if (strcmp(layerName, layerPropName) == 0) {
        layerFound = true;
        break;
      }
    }
    if (!layerFound) {
      return false;
    }
  }
  free(avaliableLayers);
  return true;
}

typedef struct {
  uint32_t graphicsFamily;
  uint32_t presentFamily;
  bool isSetGraphicsFamily;
  bool isSetPresentFamily;
} QueueFamilyIndices;

typedef struct {
  VkBuffer buffer;
  VkDeviceMemory memory;
} Create_Buffer;

typedef struct {
  VkImage image;
  VkDeviceMemory memory;
} Create_Image;

QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device) {
  QueueFamilyIndices indices = {.isSetGraphicsFamily = false};

  VkBool32 presentSupport = false;

  uint32_t queueFamilyCount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, NULL);
  VkQueueFamilyProperties *queueFamilies = malloc(sizeof(VkQueueFamilyProperties) * queueFamilyCount);
  vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies);

  for (uint32_t i = 0; i < queueFamilyCount; i++) {
    VkQueueFamilyProperties queueFamiliy = queueFamilies[i];
    vkGetPhysicalDeviceSurfaceSupportKHR(device, i, app->surface, &presentSupport);
    if (queueFamiliy.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      indices.graphicsFamily = i;
      indices.isSetGraphicsFamily = true;
    }
    if (presentSupport) {
      indices.presentFamily = i;
      indices.isSetPresentFamily = true;
      app->queueIndex = i;
    }
  }

  free(queueFamilies);
  return indices;
}
static void framebufferResizeCallback(GLFWwindow *window, int width, int height) { app->framebufferResized = true; }
VkExtent2D chooseSwapExtent(VkSurfaceCapabilitiesKHR capabilities) {
  if (capabilities.currentExtent.width != UINT32_MAX) {
    return capabilities.currentExtent;
  }
  int width, height;
  glfwGetFramebufferSize(app->window, &width, &height);
  if (width > capabilities.maxImageExtent.width) {
    width = capabilities.maxImageExtent.width;
  }
  if (width < capabilities.minImageExtent.width) {
    width = capabilities.minImageExtent.width;
  }
  if (height > capabilities.maxImageExtent.height) {
    height = capabilities.maxImageExtent.height;
  }
  if (width < capabilities.minImageExtent.height) {
    width = capabilities.minImageExtent.height;
  }
  VkExtent2D result;
  result.height = height;
  result.width = width;
  return result;
}
uint32_t chooseSwapMinImageCount(VkSurfaceCapabilitiesKHR capabilities) {
  uint32_t minImageCount = 3u > capabilities.minImageCount ? 3u : capabilities.minImageCount;
  if ((0 < capabilities.maxImageCount) && (capabilities.maxImageCount < minImageCount)) {
    minImageCount = capabilities.maxImageCount;
  }
  return minImageCount;
}
VkSurfaceFormatKHR chooseSwapSurfaceFormat(VkSurfaceFormatKHR *avaliableFormats, int count) {
  VkSurfaceFormatKHR result = avaliableFormats[0];

  for (int i = 0; i < count; i++) {
    VkSurfaceFormatKHR format = avaliableFormats[i];
    if (format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && format.format == VK_FORMAT_B8G8R8A8_SRGB) {
      result = format;
      break;
    }
  }
  return result;
}
VkPresentModeKHR chooseSwapPresentMode(VkPresentModeKHR *avaliablePresentModes, int count) {
  VkPresentModeKHR result = VK_PRESENT_MODE_FIFO_KHR;
  for (int i = 0; i < count; i++) {
    VkPresentModeKHR presentMode = avaliablePresentModes[i];
    if (presentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
      result = presentMode;
    }
  }
  return result;
}
int rateDeviceSuitabilty(VkPhysicalDevice device) {
  int score = 0;
  VkPhysicalDeviceProperties properties;
  vkGetPhysicalDeviceProperties(device, &properties);

  if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
    score += 100;
  }

  QueueFamilyIndices indices = findQueueFamilies(device);
  if (!indices.isSetGraphicsFamily || !indices.isSetPresentFamily) {
    return -1;
  }
  return score;
}
VkShaderModule createShaderModule(const char *code, size_t size) {
  VkShaderModuleCreateInfo shaderCreateInfo = {0};
  shaderCreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  shaderCreateInfo.codeSize = size;
  shaderCreateInfo.pCode = (uint32_t *)code;
  VkShaderModule result;
  vkCreateShaderModule(app->device, &shaderCreateInfo, NULL, &result);
  return result;
}
void transition_image_layout(VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                             VkAccessFlags2 src_access_mask, VkAccessFlags2 dst_access_mask,
                             VkPipelineStageFlags2 src_stage_mask, VkPipelineStageFlags2 dst_stage_mask,
                             VkImageAspectFlags image_aspect_flags

) {
  VkImageMemoryBarrier2 barrier = {0};
  barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
  barrier.srcStageMask = src_stage_mask;
  barrier.srcAccessMask = src_access_mask;
  barrier.dstStageMask = dst_stage_mask;
  barrier.dstAccessMask = dst_access_mask;
  barrier.oldLayout = old_layout;
  barrier.newLayout = new_layout;
  barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.image = image;
  barrier.subresourceRange = (VkImageSubresourceRange){.aspectMask = image_aspect_flags,
                                                       .baseMipLevel = 0,
                                                       .levelCount = 1,
                                                       .baseArrayLayer = 0,
                                                       .layerCount = 1};
  VkDependencyFlags d_flags = {0};

  VkDependencyInfo dependency_info = (VkDependencyInfo){
      .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
      .dependencyFlags = d_flags,
      .imageMemoryBarrierCount = 1,
      .pImageMemoryBarriers = &barrier,
  };
  vkCmdPipelineBarrier2(app->commandBuffers[app->frameIndex], &dependency_info);
}
uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) {
  VkPhysicalDeviceMemoryProperties memProperties = {0};
  vkGetPhysicalDeviceMemoryProperties(app->physicalDevice, &memProperties);
  for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
    if (typeFilter & (1 << i) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
      return i;
    }
  }
  throw("unable to find suitable device memory\n");
  return 0;
}
Create_Buffer createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties) {
  VkBufferCreateInfo bufferInfo = {0};
  bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bufferInfo.size = size;
  bufferInfo.usage = usage;

  VkBuffer buffer;
  vkCreateBuffer(app->device, &bufferInfo, VK_NULL_HANDLE, &buffer);

  VkMemoryRequirements memRequirements;
  vkGetBufferMemoryRequirements(app->device, buffer, &memRequirements);

  VkMemoryAllocateInfo allocInfo = {0};
  allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  allocInfo.allocationSize = memRequirements.size;
  allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);

  VkDeviceMemory deviceMemory;
  vkAllocateMemory(app->device, &allocInfo, VK_NULL_HANDLE, &deviceMemory);

  vkBindBufferMemory(app->device, buffer, deviceMemory, 0);

  Create_Buffer result;
  result.buffer = buffer;
  result.memory = deviceMemory;
  return result;
}
Create_Image createImage(uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties){

  VkImageCreateInfo imageInfo = {0};
  imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  imageInfo.imageType = VK_IMAGE_TYPE_2D;
  imageInfo.format = format;
  imageInfo.extent = (VkExtent3D){width, height, 1};
  imageInfo.mipLevels = 1;
  imageInfo. arrayLayers = 1;
  imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
  imageInfo.usage = usage;
  imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  
  VkImage image = {0};
  vkCreateImage(app->device, &imageInfo, VK_NULL_HANDLE, &image);
  
  VkMemoryRequirements memRequirements = {0};
  vkGetImageMemoryRequirements(app->device, image, &memRequirements);

  VkMemoryAllocateInfo allocInfo = {0};
  allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  allocInfo.allocationSize = memRequirements.size;
  allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);

  VkDeviceMemory imageMemory = {0};
  vkAllocateMemory(app->device, &allocInfo, VK_NULL_HANDLE, &imageMemory);

  vkBindImageMemory(app->device, image, imageMemory, 0);

  Create_Image result;
  result.image = image;
  result.memory = imageMemory;
  return result;
}
VkFormat findSupportedFormat(VkFormat *candidates, uint32_t candidateCount, VkImageTiling tiling,
                             VkFormatFeatureFlags features) {
  for (uint32_t i = 0; i < candidateCount; i++) {
    VkFormatProperties props = {0};
    vkGetPhysicalDeviceFormatProperties(app->physicalDevice, candidates[i], &props);
    if (((tiling == VK_IMAGE_TILING_LINEAR) && (props.linearTilingFeatures & features)) ||
        (tiling == VK_IMAGE_TILING_OPTIMAL) && (props.optimalTilingFeatures & features)) {
      return candidates[i];
    }
  }
  throw("unable to find supported format");
  return candidates[0];
}
VkFormat findDepthFormat() {
  VkFormat candidates[3] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
  return findSupportedFormat(candidates, 3, VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}
VkCommandBuffer beginSingleTimeCommands(){
  VkCommandBufferAllocateInfo allocInfo = {0};
  allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocInfo.commandPool = app->commandPool;
  allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocInfo.commandBufferCount = 1;

  VkCommandBuffer result = {0};
  vkAllocateCommandBuffers(app->device, &allocInfo, &result);

  VkCommandBufferBeginInfo beginInfo = {0};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

  vkBeginCommandBuffer(result, &beginInfo);
  return result;
}
void endSingleTimeCommands(VkCommandBuffer *commandBuffer){
  vkEndCommandBuffer(*commandBuffer);
  
  VkSubmitInfo submitInfo = {0};
  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers = commandBuffer;

  vkQueueSubmit(app->graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
  vkQueueWaitIdle(app->graphicsQueue);
  vkFreeCommandBuffers(app->device, app->commandPool, 1, commandBuffer);
}
void transitionImageLayout(VkCommandBuffer *commandBuffer, VkImage* image, VkImageLayout oldLayout, VkImageLayout newLayout){
  VkImageMemoryBarrier barrier = {
    .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
    .oldLayout = oldLayout,
    .newLayout = newLayout,
    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .image = *image,
    .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}
  };
  VkPipelineStageFlags sourceStage;
  VkPipelineStageFlags destinationStage;

  if(oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL){
    barrier.srcAccessMask = (VkAccessFlags){};
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
  }
  else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL){
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
  }
  else{
    throw("unsupported layout transition");
  }

  vkCmdPipelineBarrier(
      *commandBuffer,
      sourceStage, destinationStage, 
      0,
      0, NULL,
      0, NULL,
      1, &barrier
      );

}
void copyBufferToImage(VkCommandBuffer* commandBuffer, VkBuffer* buffer, VkImage* image, uint32_t width, uint32_t height){
  VkBufferImageCopy region = {
    .bufferOffset = 0,
    .bufferRowLength = 0,
    .bufferImageHeight = 0,
    .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
    .imageOffset = {0, 0, 0},
    .imageExtent = {width, height, 1},
  };
  vkCmdCopyBufferToImage(*commandBuffer, *buffer, *image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}
VkImageView createImageView(VkImage* image, VkFormat format, VkImageAspectFlags aspectFlags){
  VkImageViewCreateInfo imageViewCreateInfo = {
    .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
    .viewType = VK_IMAGE_VIEW_TYPE_2D,
    .format = format,
    .subresourceRange = (VkImageSubresourceRange){.aspectMask = aspectFlags, .levelCount = 1, .layerCount = 1},
    .image = *image,
  };
  VkImageView result;
  vkCreateImageView(app->device, &imageViewCreateInfo, NULL, &result);
  return result;
}
void read_file_callback(void*ctx, const char* filename, int is_mtl, const char* obj_filename, char** buf, size_t* len){
    (void)ctx;
    (void)is_mtl;
    (void)obj_filename;
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        *buf = NULL;
        *len = 0;
        return;
    }
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (file_size <= 0) {
        fclose(fp);
        *buf = NULL;
        *len = 0;
        return;
    }
    *buf = (char *)malloc((size_t)file_size + 1);
    *len = fread(*buf, 1, (size_t)file_size, fp);
    (*buf)[*len] = '\0';
    fclose(fp);
}
// void loadModel(){
//
//   typedef struct {
//     uint64_t id;
//     uint32_t index;
//     UT_hash_handle hh;
//   } vert_hash;
//
//   vert_hash* vhash = NULL;
//
//   app->vertices = arr_create(sizeof(Vertex));
//   app->indices = arr_create(sizeof(uint32_t));
//   tinyobj_attrib_t attrib;
//
//   tinyobj_shape_t* shapes = NULL;
//   size_t num_shapes = 0;
//   tinyobj_material_t* materials = NULL;
//   size_t num_mats = 0;
//
//   int success = tinyobj_parse_obj(
//       &attrib,
//       &shapes,
//       &num_shapes,
//       &materials,
//       &num_mats,
//       MODEL_PATH,
//       read_file_callback,
//       NULL,
//       TINYOBJ_FLAG_TRIANGULATE
//   );
//
//   if(success != TINYOBJ_SUCCESS){
//     fprintf(stderr, "failed to load obj error %d \n", success);
//     throw("");
//   }
//   uint32_t vertCounter = 0;
//   for(int i = 0; i < attrib.num_faces; i++){
//     tinyobj_vertex_index_t index = attrib.faces[i];
//     uint64_t unique_key = ((uint64_t)(uint32_t)index.v_idx << 32) | (uint32_t)(index.vt_idx);
//
//     Vertex v = {0};
//
//     v.pos[0] = attrib.vertices[3 * index.v_idx + 0];
//     v.pos[1] = attrib.vertices[3 * index.v_idx + 1];
//     v.pos[2] = attrib.vertices[3 * index.v_idx + 2];
//
//     v.texCoord[0] = attrib.texcoords[2 * index.vt_idx + 0];
//     v.texCoord[1] = 1.0f - attrib.texcoords[2 * index.vt_idx + 1];
//
//     // arr_push(&app->vertices, &v);
//     // arr_push(&app->indices, &i);
//     vert_hash* existing;
//     HASH_FIND(hh, vhash, &unique_key, sizeof(uint64_t), existing);
//     if(!existing){
//       vert_hash* newVert = malloc(sizeof(vert_hash));
//       newVert->id = unique_key;
//       newVert->index = vertCounter++;
//       arr_push(&app->vertices, &v);
//       arr_push(&app->indices, &newVert->index);
//       HASH_ADD(hh, vhash, id, sizeof(uint64_t), newVert);
//     }else{
//       arr_push(&app->indices, &existing->index);
//     }
//   }
//   vert_hash *current, *temp;
//   HASH_ITER(hh, vhash, current, temp){
//     HASH_DEL(vhash, current);
//     free(current);
//   }
//   HASH_CLEAR(hh, vhash);
// }
void createMesh(uint32_t w, uint32_t h, uint32_t f_w, uint32_t f_h){
  app->vertices = arr_create(sizeof(Vertex));
  app->indices = arr_create(sizeof(uint32_t));

  uint32_t index_counter = 0;
  for(int i = 0; i < f_h; i++){
    for(int j = 0; j < f_w; j++){
      Vertex v = {0};
      float x_pos = (float)i / (float)f_h * w - (float)w / 2.0f;
      float z_pos = (float)j / (float)f_w * h - (float)h / 2.0f;
      v.pos[0] = x_pos;
      v.pos[1] = 0.0f;
      v.pos[2] = z_pos;
      v.col[0] = 0.0f;
      v.col[1] = 0.0f;
      v.col[2] = 1.0f;
      arr_push(&app->vertices, &v);
    }
  }
  for(int i = 0; i < f_h - 1; i++){
    for(int j = 0; j < f_w - 1; j++){
      uint32_t one = j + (i * f_w);
      uint32_t two = j + (i * f_w) + 1; 
      uint32_t three = j + ((i + 1) * f_w); 
      uint32_t four = j + ((i + 1) * f_w) + 1; 
      arr_push(&app->indices, &one);
      arr_push(&app->indices, &two);
      arr_push(&app->indices, &three);
      arr_push(&app->indices, &two);
      arr_push(&app->indices, &three);
      arr_push(&app->indices, &four);
    }
  }
}
void mouse_callback(GLFWwindow* window, double x, double y){
  static bool init = false;
  static float lastX = 0.0f;
  static float lastY = 0.0f;
  if(!init){
    init = true;
    lastX = (float)x;
    lastY = (float)y;
  }
  float xPos = (float)x - lastX;
  float yPos = (float)y - lastY;
  // printf("x %f\n", x);
  // printf("y %f\n", y);
  // printf("lastx %f\n", lastX);
  // printf("lasty %f\n", lastY);
  // printf("thisx %f\n", xPos);
  // printf("thisy %f\n", yPos);
  lastX = (float)x;
  lastY = (float)y;
  camera_mouse_handler(&app->camera, xPos, yPos);
}
void initWindow() {
  glfwInit();
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
  app->window = glfwCreateWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "VulkanApp", NULL, NULL);
  glfwSetFramebufferSizeCallback(app->window, framebufferResizeCallback);
  glfwSetCursorPosCallback(app->window, mouse_callback);
  glfwSetInputMode(app->window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
}
void createSurface() {
  if (glfwCreateWindowSurface(app->instance, app->window, NULL, &app->surface) != VK_SUCCESS) {
    throw("failed to create surface\n");
  }
}
void createInstance() {
  if (enableValidationLayers && !checkValidationLayerSupport()) {
    throw("validation layers not avaliable\n");
  }
  VkApplicationInfo appInfo = {0};
  appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  appInfo.pApplicationName = "Hello triangle";
  appInfo.applicationVersion = VK_MAKE_VERSION(1, 3, 0);
  appInfo.engineVersion = VK_MAKE_VERSION(1, 3, 0);
  appInfo.pEngineName = "No engine";
  appInfo.apiVersion = VK_API_VERSION_1_4;

  VkInstanceCreateInfo createInfo = {0};
  createInfo.pApplicationInfo = &appInfo;
  createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

  uint32_t glfwExtensionCount = 0;
  const char **glfwExtensions;
  glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

  createInfo.enabledExtensionCount = glfwExtensionCount;
  createInfo.ppEnabledExtensionNames = glfwExtensions;

  uint32_t extensionCount = 0;
  vkEnumerateInstanceExtensionProperties(NULL, &extensionCount, NULL);

  VkExtensionProperties *extensions = malloc(sizeof(VkExtensionProperties) * extensionCount);
  vkEnumerateInstanceExtensionProperties(NULL, &extensionCount, extensions);

  for (uint32_t i = 0; i < extensionCount; i++) {
    printf("%s\n", extensions[i].extensionName);
  }

  if (enableValidationLayers) {
    createInfo.enabledLayerCount = vLayersCount;
    createInfo.ppEnabledLayerNames = validationLayers;
  } else {
    createInfo.enabledLayerCount = 0;
  }
  if (vkCreateInstance(&createInfo, NULL, &app->instance) != VK_SUCCESS) {
    printf("failed to create instance\n");
    exit(-1);
  }

  free(extensions);
}
void pickPhysicalDevice() {
  uint32_t deviceCount = 0;
  vkEnumeratePhysicalDevices(app->instance, &deviceCount, NULL);

  if (deviceCount == 0) {
    throw("failed to find physical devices\n");
  }

  VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
  int deviceScore = 0;
  VkPhysicalDevice *devices = malloc(sizeof(VkPhysicalDevice) * deviceCount);
  vkEnumeratePhysicalDevices(app->instance, &deviceCount, devices);

  for (uint32_t i = 0; i < deviceCount; i++) {
    int devScore = rateDeviceSuitabilty(devices[i]);
    if (devScore >= deviceScore) {
      physicalDevice = devices[i];
      deviceScore = devScore;
    }
  }

  if (physicalDevice == VK_NULL_HANDLE) {
    throw("failed to find suitable GPU\n");
  }
  app->physicalDevice = physicalDevice;
  free(devices);
}
void createLogicalDevice() {
  QueueFamilyIndices indices = findQueueFamilies(app->physicalDevice);
  int queueCount = 0;
  if (indices.presentFamily == indices.graphicsFamily) {
    queueCount = 1;
  } else {
    queueCount = 2;
  }
  VkDeviceQueueCreateInfo *queueCreateInfos = malloc(sizeof(VkDeviceQueueCreateInfo) * queueCount);

  float queuePriority = 1.0f;
  // dodgy implementation
  for (int i = 0; i < queueCount; i++) {
    VkDeviceQueueCreateInfo queueCreateInfo = {0};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = i == 0 ? indices.graphicsFamily : indices.presentFamily;
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = &queuePriority;
    queueCreateInfos[i] = queueCreateInfo;
  }

  VkPhysicalDeviceVulkan13Features features13 = {0};
  features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
  features13.dynamicRendering = VK_TRUE;
  features13.synchronization2 = VK_TRUE;

  VkPhysicalDeviceVulkan11Features features11 = {0};
  features11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
  features11.shaderDrawParameters = VK_TRUE;
  features11.pNext = &features13;

  VkPhysicalDeviceFeatures2 features2 = {0};
  features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  features2.features.samplerAnisotropy = VK_TRUE;
  features2.pNext = &features11;

  VkDeviceCreateInfo createInfo = {0};
  createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  createInfo.pNext = &features2;
  createInfo.pQueueCreateInfos = queueCreateInfos;
  createInfo.queueCreateInfoCount = queueCount;
  createInfo.enabledExtensionCount = deviceExtensionCount;
  createInfo.ppEnabledExtensionNames = requiredDeviceExtension;

  if (vkCreateDevice(app->physicalDevice, &createInfo, NULL, &app->device) != VK_SUCCESS) {
    throw("failed to create logical device \n");
  }
  vkGetDeviceQueue(app->device, indices.graphicsFamily, 0, &app->graphicsQueue);
  vkGetDeviceQueue(app->device, indices.presentFamily, 0, &app->presentQueue);
  free(queueCreateInfos);
}
void createSwapChain() {
  VkSurfaceCapabilitiesKHR surfaceCapabilities = {0};
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(app->physicalDevice, app->surface, &surfaceCapabilities);
  app->swapChainExtent = chooseSwapExtent(surfaceCapabilities);

  uint32_t presentModeCount = 0;
  vkGetPhysicalDeviceSurfacePresentModesKHR(app->physicalDevice, app->surface, &presentModeCount, NULL);
  VkPresentModeKHR *avaliablePresentModes = malloc(sizeof(VkPresentModeKHR) * presentModeCount);
  vkGetPhysicalDeviceSurfacePresentModesKHR(app->physicalDevice, app->surface, &presentModeCount,
                                            avaliablePresentModes);

  uint32_t surfaceFormatCount = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(app->physicalDevice, app->surface, &surfaceFormatCount, NULL);
  VkSurfaceFormatKHR *avaliableSurfaceFormats = malloc(sizeof(VkSurfaceFormatKHR) * surfaceFormatCount);
  vkGetPhysicalDeviceSurfaceFormatsKHR(app->physicalDevice, app->surface, &surfaceFormatCount, avaliableSurfaceFormats);
  app->swapChainSurfaceFormat = chooseSwapSurfaceFormat(avaliableSurfaceFormats, surfaceFormatCount);

  uint32_t minImageCount = chooseSwapMinImageCount(surfaceCapabilities);
  app->swapChainImageCount = minImageCount;
  app->swapChainImages = malloc(sizeof(VkImage) * minImageCount);

  // printf("actual image count %u\n", app->swapChainImageCount);
  VkSwapchainCreateInfoKHR swapChainCreateInfo = {0};
  swapChainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
  swapChainCreateInfo.surface = app->surface;
  swapChainCreateInfo.minImageCount = minImageCount;
  swapChainCreateInfo.imageFormat = app->swapChainSurfaceFormat.format;
  swapChainCreateInfo.imageColorSpace = app->swapChainSurfaceFormat.colorSpace;
  swapChainCreateInfo.imageExtent = app->swapChainExtent;
  swapChainCreateInfo.imageArrayLayers = 1;
  swapChainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  swapChainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  swapChainCreateInfo.preTransform = surfaceCapabilities.currentTransform;
  swapChainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  swapChainCreateInfo.presentMode = chooseSwapPresentMode(avaliablePresentModes, presentModeCount);
  swapChainCreateInfo.clipped = true;
  swapChainCreateInfo.oldSwapchain = NULL;

  vkCreateSwapchainKHR(app->device, &swapChainCreateInfo, NULL, &app->swapChain);
  vkGetSwapchainImagesKHR(app->device, app->swapChain, &app->swapChainImageCount, NULL);
  app->swapChainImages = realloc(app->swapChainImages, sizeof(VkImage) * app->swapChainImageCount);
  vkGetSwapchainImagesKHR(app->device, app->swapChain, &app->swapChainImageCount, app->swapChainImages);

  free(avaliableSurfaceFormats);
  free(avaliablePresentModes);
}
void createImageViews() {
  app->swapChainImageViewCount = app->swapChainImageCount;
  app->swapChainImageViews = malloc(sizeof(VkImageView) * app->swapChainImageViewCount);
  for (uint32_t i = 0; i < app->swapChainImageCount; i++) {
    app->swapChainImageViews[i] = createImageView(&app->swapChainImages[i], app->swapChainSurfaceFormat.format, VK_IMAGE_ASPECT_COLOR_BIT);
  }
}
void createDescriptorSetLayout() {

  VkDescriptorSetLayoutBinding bindings[2];

  VkDescriptorSetLayoutBinding uboVertexBinding = {0};
  uboVertexBinding.binding = 0;
  uboVertexBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  uboVertexBinding.descriptorCount = 1;
  uboVertexBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

  VkDescriptorSetLayoutBinding uboSamplerBinding = {0};
  uboSamplerBinding.binding = 1;
  uboSamplerBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  uboSamplerBinding.descriptorCount = 1;
  uboSamplerBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT;

  bindings[0] = uboVertexBinding;
  bindings[1] = uboSamplerBinding;

  VkDescriptorSetLayoutCreateInfo createInfo = {0};
  createInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  createInfo.bindingCount = 2;
  createInfo.pBindings = bindings;

  vkCreateDescriptorSetLayout(app->device, &createInfo, VK_NULL_HANDLE, &app->descriptorLayout);
}
void createGraphicsPipeline() {
  size_t codeSize;
  char *shaderCode = readFile("slang.spv", &codeSize);
  VkShaderModule shader = createShaderModule(shaderCode, codeSize);

  VkPipelineShaderStageCreateInfo vertShaderStageInfo = {0};
  vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
  vertShaderStageInfo.module = shader;
  vertShaderStageInfo.pName = "vertMain";

  VkPipelineShaderStageCreateInfo fragShaderStageInfo = {0};
  fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  fragShaderStageInfo.module = shader;
  fragShaderStageInfo.pName = "fragMain";

  VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

  VkVertexInputBindingDescription bindingDescription = getVertexBindingDescription();
  Vertex_Attribute_Description_result attributeDescription = getVertexAtrributeDescription();

  VkPipelineVertexInputStateCreateInfo vertexInputInfo = {0};
  vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
  vertexInputInfo.vertexBindingDescriptionCount = 1;
  vertexInputInfo.vertexAttributeDescriptionCount = attributeDescription.count;
  vertexInputInfo.pVertexAttributeDescriptions = attributeDescription.attribs;
  vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
  VkPipelineInputAssemblyStateCreateInfo inputAssembly = {0};
  inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkPipelineViewportStateCreateInfo viewportState = {0};
  viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
  viewportState.viewportCount = 1;
  viewportState.scissorCount = 1;

  VkPipelineRasterizationStateCreateInfo rasterizer = {0};
  rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
  rasterizer.depthClampEnable = VK_FALSE;
  rasterizer.rasterizerDiscardEnable = VK_FALSE;
  rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
  rasterizer.cullMode = VK_CULL_MODE_NONE;
  rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
  rasterizer.depthClampEnable = VK_FALSE;
  rasterizer.lineWidth = 1.0f;

  VkPipelineMultisampleStateCreateInfo multisampling = {0};
  multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
  multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  multisampling.sampleShadingEnable = VK_FALSE;

  VkPipelineColorBlendAttachmentState colorBlendAttachment = {0};
  colorBlendAttachment.blendEnable = VK_FALSE;
  colorBlendAttachment.colorWriteMask =
      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

  VkPipelineColorBlendStateCreateInfo colorBlending = {0};
  colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
  colorBlending.logicOpEnable = VK_FALSE;
  colorBlending.logicOp = VK_LOGIC_OP_COPY;
  colorBlending.attachmentCount = 1;
  colorBlending.pAttachments = &colorBlendAttachment;

  VkPipelineDepthStencilStateCreateInfo depthStencil = {0};
  depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
  depthStencil.depthTestEnable = VK_TRUE;
  depthStencil.depthWriteEnable = VK_TRUE;
  depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
  depthStencil.depthBoundsTestEnable = VK_FALSE;
  depthStencil.stencilTestEnable = VK_FALSE;

  VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dynamicState = {0};
  dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  dynamicState.dynamicStateCount = 2;
  dynamicState.pDynamicStates = dynamicStates;

  VkPipelineLayoutCreateInfo pipelineLayoutInfo = {0};
  pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  pipelineLayoutInfo.pushConstantRangeCount = 0;
  pipelineLayoutInfo.pSetLayouts = &app->descriptorLayout;
  pipelineLayoutInfo.setLayoutCount = 1;

  vkCreatePipelineLayout(app->device, &pipelineLayoutInfo, NULL, &app->pipelineLayout);

  VkFormat depthFormat = findDepthFormat();

  VkPipelineRenderingCreateInfo pipelineRenderingCreateInfo = {0};
  pipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
  pipelineRenderingCreateInfo.colorAttachmentCount = 1;
  pipelineRenderingCreateInfo.depthAttachmentFormat = depthFormat,
  pipelineRenderingCreateInfo.pColorAttachmentFormats = &app->swapChainSurfaceFormat.format;

  VkGraphicsPipelineCreateInfo graphicsPipelineCreateInfo = {0};
  graphicsPipelineCreateInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  graphicsPipelineCreateInfo.stageCount = 2;
  graphicsPipelineCreateInfo.pStages = shaderStages;
  graphicsPipelineCreateInfo.pVertexInputState = &vertexInputInfo;
  graphicsPipelineCreateInfo.pViewportState = &viewportState;
  graphicsPipelineCreateInfo.pInputAssemblyState = &inputAssembly;
  graphicsPipelineCreateInfo.pRasterizationState = &rasterizer;
  graphicsPipelineCreateInfo.pMultisampleState = &multisampling;
  graphicsPipelineCreateInfo.pColorBlendState = &colorBlending;
  graphicsPipelineCreateInfo.pDynamicState = &dynamicState;
  graphicsPipelineCreateInfo.pDepthStencilState = &depthStencil;
  graphicsPipelineCreateInfo.layout = app->pipelineLayout;
  graphicsPipelineCreateInfo.renderPass = NULL;
  graphicsPipelineCreateInfo.pNext = &pipelineRenderingCreateInfo;

  vkCreateGraphicsPipelines(app->device, VK_NULL_HANDLE, 1, &graphicsPipelineCreateInfo, VK_NULL_HANDLE,
                            &app->graphicsPipeline);
  free(shaderCode);
  free(attributeDescription.attribs);
}
void createCommandPool() {
  VkCommandPoolCreateInfo poolInfo = {0};
  poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  poolInfo.queueFamilyIndex = app->queueIndex;

  vkCreateCommandPool(app->device, &poolInfo, VK_NULL_HANDLE, &app->commandPool);
}
void createCommandBuffers() {
  VkCommandBufferAllocateInfo allocInfo = {0};
  allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocInfo.commandPool = app->commandPool;
  allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocInfo.commandBufferCount = 2;

  vkAllocateCommandBuffers(app->device, &allocInfo, app->commandBuffers);
}
void copyBuffer(VkBuffer src, VkBuffer dst, VkDeviceSize size) {
  VkCommandBuffer copyCommandBuffer = beginSingleTimeCommands();

  VkBufferCopy copyRegion = {0};
  copyRegion.size = size;
  copyRegion.srcOffset = 0;
  copyRegion.dstOffset = 0;
  vkCmdCopyBuffer(copyCommandBuffer, src, dst, 1, &copyRegion);

  endSingleTimeCommands(&copyCommandBuffer);
}
void createVertexBuffer(VkBuffer* buffer, VkDeviceMemory* bufferMemory, u32 element_size, u32 element_count, void* vertex_data) {
  VkDeviceSize allocSize = element_size * element_count;
  Create_Buffer stagingBuffer =
      createBuffer(allocSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

  void *data;
  vkMapMemory(app->device, stagingBuffer.memory, 0, allocSize, 0, &data);
  memcpy(data, vertex_data, allocSize);
  vkUnmapMemory(app->device, stagingBuffer.memory);

  Create_Buffer vertexBuffer =
      createBuffer(allocSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  copyBuffer(stagingBuffer.buffer, vertexBuffer.buffer, allocSize);
  *bufferMemory = vertexBuffer.memory;
  *buffer = vertexBuffer.buffer;
}
void createIndexBuffer() {
  VkDeviceSize bufferSize = app->indices.count * app->indices.element_size;
  Create_Buffer stagingBuffer =
      createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
  void *data;
  vkMapMemory(app->device, stagingBuffer.memory, 0, bufferSize, 0, &data);
  memcpy(data, app->indices.data, bufferSize);
  vkUnmapMemory(app->device, stagingBuffer.memory);

  Create_Buffer indexBuffer =
      createBuffer(bufferSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  copyBuffer(stagingBuffer.buffer, indexBuffer.buffer, bufferSize);
  app->indexBufferMemory = indexBuffer.memory;
  app->indexBuffer = indexBuffer.buffer;
}
#define NOISE_W 2500
#define NOISE_H 2500
NoiseParams noise_params;
NoiseColours noise_colours;
void init_noise_params(){
  ColourRange ranges[4] = {
    init_range(0x010e4a, 0x0CA9F2, 0.485f, 1.0f),
    init_range(0xEAF518,0xEAF518 , 0.5f, 0.0f),
    init_range(0x48F73B,0x0C5C06, 0.7f, 0.0f),
    init_range(0x6b6b6b,0xFFFFFF, 1.0f, 0.8f),
  };
  noise_params = (NoiseParams){
    .xOffset = 0.0f,
    .yOffset = 0.0f,
    .octaves = 10.0f,
    .amplitude = 1.0f,
    .frequency = 2.0f,
    .gain = 0.53f,
  };
  noise_colours = init_colours(ranges, 4);
}
void createTextureImage() {
  int texWidth, texHeight, texChannels;
  VkDeviceSize imageSize = texWidth * texHeight * 4;
  // stbi_uc *pixels = stbi_load(TEXTURE_PATH, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
  // if (!pixels) {
  //   throw("failed to load texture image\n");
  // }
  
  texWidth =  20;
  texHeight = 20;
  noise_params.xOffset += 0.5f;
  Noise n = noise_rgba(20, 20, &noise_params, &noise_colours);
  imageSize = texWidth * texHeight * 4;

  Create_Buffer stagingBuffer =
      createBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
  void *data;
  vkMapMemory(app->device, stagingBuffer.memory, 0, imageSize, 0, &data);
  // memcpy(data, pixels, imageSize);
  memcpy(data, n.data, imageSize);

  vkUnmapMemory(app->device, stagingBuffer.memory);
  // stbi_image_free(pixels);
  free(n.data);

  Create_Image image = createImage(texWidth, texHeight, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_OPTIMAL, 
                                   VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  app->textureImage = image.image;
  app->textureImageMemory = image.memory;

  VkCommandBuffer cmdBuffer = beginSingleTimeCommands();
  transitionImageLayout(&cmdBuffer, &app->textureImage,VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
  copyBufferToImage(&cmdBuffer, &stagingBuffer.buffer, &app->textureImage, texWidth, texHeight);
  transitionImageLayout(&cmdBuffer, &app->textureImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  endSingleTimeCommands(&cmdBuffer);

}
void createTextureImageView(){
  app->textureImageView = createImageView(&app->textureImage, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT);
}
void createTextureSampler(){
  VkPhysicalDeviceProperties properties;
  vkGetPhysicalDeviceProperties(app->physicalDevice, &properties);
  VkSamplerCreateInfo samplerInfo = {
    .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
    .magFilter = VK_FILTER_LINEAR,
    .minFilter = VK_FILTER_LINEAR,
    .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
    .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,
    .anisotropyEnable = VK_TRUE,
    .maxAnisotropy = properties.limits.maxSamplerAnisotropy,
    .compareEnable = VK_FALSE,
    .compareOp = VK_COMPARE_OP_ALWAYS,
  };
  samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
  samplerInfo.unnormalizedCoordinates = VK_FALSE;
  samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  samplerInfo.mipLodBias = 0.0f;
  samplerInfo.minLod = 0.0f;
  samplerInfo.maxLod = 0.0f;

  vkCreateSampler(app->device, &samplerInfo, NULL, &app->textureSampler);

}
void createDepthResources() { 
  VkFormat depthFormat = findDepthFormat(); 
  Create_Image image = createImage(
      app->swapChainExtent.width, 
      app->swapChainExtent.height, 
      depthFormat, 
      VK_IMAGE_TILING_OPTIMAL, 
      VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
      );
  app->depthImage = image.image;
  app->depthImageMemory = image.memory;
  app->depthImageView = createImageView(&app->depthImage, depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT);

}
void createUniformBuffers() {
  app->uniformBuffersCount = FRAMES_IN_FLIGHT;
  for (uint32_t i = 0; i < FRAMES_IN_FLIGHT; i++) {
    VkDeviceSize bufferSize = sizeof(UniformBufferObject);
    Create_Buffer buffer = createBuffer(bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    vkMapMemory(app->device, buffer.memory, 0, bufferSize, 0, &app->uniformBuffersMapped[i]);
    app->uniformBuffers[i] = buffer.buffer;
    app->uniformBufferMemory[i] = buffer.memory;
  }
}
void createDescriptorPools() {
  VkDescriptorPoolSize poolSizes[2];

  poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  poolSizes[0].descriptorCount = FRAMES_IN_FLIGHT;
  poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  poolSizes[1].descriptorCount = FRAMES_IN_FLIGHT;

  VkDescriptorPoolCreateInfo pInfo = {0};
  pInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
  pInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
  pInfo.maxSets = FRAMES_IN_FLIGHT;
  pInfo.poolSizeCount = 2;
  pInfo.pPoolSizes = poolSizes;

  vkCreateDescriptorPool(app->device, &pInfo, VK_NULL_HANDLE, &app->descriptorPool);
}
void createDescriptorSets(bool create) {
  VkDescriptorSetLayout layouts[FRAMES_IN_FLIGHT];
  for (int i = 0; i < FRAMES_IN_FLIGHT; i++) {
    layouts[i] = app->descriptorLayout;
  }
  VkDescriptorSetAllocateInfo allocInfo = {0};
  allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  allocInfo.descriptorPool = app->descriptorPool;
  allocInfo.descriptorSetCount = FRAMES_IN_FLIGHT;
  allocInfo.pSetLayouts = layouts;

  if(create)  
    vkAllocateDescriptorSets(app->device, &allocInfo, app->descriptorSets);

  for (int i = 0; i < FRAMES_IN_FLIGHT; i++) {
    VkDescriptorBufferInfo bufferInfo = {
      .buffer = app->uniformBuffers[i],
      .offset = 0,
      .range = sizeof(UniformBufferObject),
    };
  
    VkDescriptorImageInfo imageInfo = {
      .sampler = app->textureSampler,
      .imageView = app->textureImageView,
      .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };

    VkWriteDescriptorSet descriptorWrites[2] = {0};
    descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[0].dstSet = app->descriptorSets[i];
    descriptorWrites[0].dstBinding = 0;
    descriptorWrites[0].dstArrayElement = 0;
    descriptorWrites[0].descriptorCount = 1;
    descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    descriptorWrites[0].pBufferInfo = &bufferInfo;
    descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[1].dstSet = app->descriptorSets[i];
    descriptorWrites[1].dstBinding = 1;
    descriptorWrites[1].dstArrayElement = 0;
    descriptorWrites[1].descriptorCount = 1;
    descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrites[1].pImageInfo = &imageInfo;
    vkUpdateDescriptorSets(app->device, 2, descriptorWrites, 0, NULL);
  }
}
void createSyncObjects() {
  VkSemaphoreCreateInfo semCreateInfo = {0};
  semCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  VkFenceCreateInfo fenceCreateInfo = {0};
  fenceCreateInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  fenceCreateInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

  vkCreateSemaphore(app->device, &semCreateInfo, VK_NULL_HANDLE, &app->presentCompleteSemaphore[0]);
  vkCreateSemaphore(app->device, &semCreateInfo, VK_NULL_HANDLE, &app->presentCompleteSemaphore[1]);

  vkCreateSemaphore(app->device, &semCreateInfo, VK_NULL_HANDLE, &app->renderFinishedSemaphore[0]);
  vkCreateSemaphore(app->device, &semCreateInfo, VK_NULL_HANDLE, &app->renderFinishedSemaphore[1]);

  vkCreateFence(app->device, &fenceCreateInfo, VK_NULL_HANDLE, &app->inFlightFences[0]);
  vkCreateFence(app->device, &fenceCreateInfo, VK_NULL_HANDLE, &app->inFlightFences[1]);
}
void cleanupSwapchain() {
  for (int i = 0; i < app->swapChainImageViewCount; i++) {
    vkDestroyImageView(app->device, app->swapChainImageViews[i], VK_NULL_HANDLE);
  }
  vkDestroySwapchainKHR(app->device, app->swapChain, VK_NULL_HANDLE);
  free(app->swapChainImages);
  free(app->swapChainImageViews);
  app->swapChainImageViews = NULL;
  app->swapChainImages = NULL;
}
void recreateSwapchain() {
  int width = 0;
  int height = 0;
  glfwGetFramebufferSize(app->window, &width, &height);
  while ((width == 0 || height == 0) && !glfwWindowShouldClose(app->window)) {
    glfwGetFramebufferSize(app->window, &width, &height);
    glfwWaitEvents();
  }
  if (glfwWindowShouldClose(app->window)) {
    return;
  }

  vkDeviceWaitIdle(app->device);
  cleanupSwapchain();
  createSwapChain();
  createImageViews();
  createDepthResources();
}
void recordCommandBuffer(uint32_t imageIndex) {
  VkCommandBufferBeginInfo bInfo = {0};
  bInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  vkBeginCommandBuffer(app->commandBuffers[app->frameIndex], &bInfo);

  transition_image_layout(
      app->swapChainImages[imageIndex],
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
      (VkAccessFlags){}, 
      VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
      VK_IMAGE_ASPECT_COLOR_BIT
  );

  transition_image_layout(
      app->depthImage,
      VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | 
        VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | 
        VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
      VK_IMAGE_ASPECT_DEPTH_BIT
  );

  VkClearValue clearColor = {.color = {.float32 = {clearColour.r, clearColour.g, clearColour.b}}};
  VkClearValue clearDepth = {.depthStencil = {.depth = 1.0f, .stencil = 0}};

  VkRenderingAttachmentInfo attachmentInfo = {0};
  attachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  attachmentInfo.imageView = app->swapChainImageViews[imageIndex];
  attachmentInfo.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  attachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  attachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  attachmentInfo.clearValue = clearColor;

  VkRenderingAttachmentInfo depthAttachmentInfo = {0};
  depthAttachmentInfo.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  depthAttachmentInfo.imageView = app->depthImageView, 
  depthAttachmentInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
  depthAttachmentInfo.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  depthAttachmentInfo.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  depthAttachmentInfo.clearValue = clearDepth;

  VkRenderingInfo renderingInfo = {0};
  renderingInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  renderingInfo.renderArea = (VkRect2D){.offset = {0, 0}, .extent = app->swapChainExtent};
  renderingInfo.layerCount = 1;
  renderingInfo.colorAttachmentCount = 1;
  renderingInfo.pColorAttachments = &attachmentInfo;
  renderingInfo.pDepthAttachment = &depthAttachmentInfo;

  VkViewport viewport = {0};
  viewport.width = (float)app->swapChainExtent.width;
  viewport.height = -(float)(app->swapChainExtent.height);
  viewport.x = 0.0f;
  viewport.y = (float)app->swapChainExtent.height;
  viewport.minDepth = 0.0f;
  viewport.maxDepth = 1.0f;
  VkRect2D scissor = {0};
  scissor.extent = app->swapChainExtent;
  VkDeviceSize offsets[] = {0};

  VkCommandBuffer b = app->commandBuffers[app->frameIndex];

  uint32_t indexCount = app->indices.count;

  vkCmdBeginRendering(b, &renderingInfo);
  vkCmdBindPipeline (b,VK_PIPELINE_BIND_POINT_GRAPHICS, app->graphicsPipeline);
  vkCmdSetViewport(b, 0, 1, &viewport);
  vkCmdSetScissor(b,0, 1, &scissor);
  vkCmdBindVertexBuffers(b,0, 1, &app->vertexBuffer, offsets);
  vkCmdBindIndexBuffer(b, app->indexBuffer, 0, VK_INDEX_TYPE_UINT32);
  vkCmdBindDescriptorSets(b, VK_PIPELINE_BIND_POINT_GRAPHICS, app->pipelineLayout, 0,
                          1, &app->descriptorSets[app->frameIndex], 0, VK_NULL_HANDLE);
  vkCmdDrawIndexed(b, indexCount, 1, 0, 0, 0);
  vkCmdEndRendering(b);

  transition_image_layout(
      app->swapChainImages[imageIndex], 
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
      VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, (VkAccessFlags){},
      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 
      VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT,
      VK_IMAGE_ASPECT_COLOR_BIT
      );

  vkEndCommandBuffer(app->commandBuffers[app->frameIndex]);
}
u32 *permutations;
vec3s lightPos = {0.0f,10.0f,10.0f};
void updateUniformBuffer(uint32_t currentImage) {
  float currentTime = glfwGetTime();
  UniformBufferObject ubo = {0};
  vec3s worldPos = {0};

  vec3s cpos = app->camera.pos;
  ubo.viewPos[0] = cpos.x;
  ubo.viewPos[1] = cpos.y;
  ubo.viewPos[2] = cpos.z;
  ubo.lightPos[0] = lightPos.x;
  ubo.lightPos[1] = lightPos.y;
  ubo.lightPos[2] = lightPos.z;
  ubo.noise_params = noise_params;
  ubo.noise_colours = noise_colours;
  ubo.deltaTime = glfwGetTime();
  ubo.model = glms_mat4_identity();
  ubo.model = glms_translate_make(worldPos);
  ubo.model = glms_rotate(
      ubo.model, glm_rad(15), (vec3s){{1.0f, 0.0f, 0.0f}});
  ubo.model = glms_scale(ubo.model, (vec3s){50.0f, 5.0f, 50.0f});
  ubo.view = camera_view_matrix(&app->camera);
  // ubo.view = glms_rotate(ubo.view, 90.0f,(vec3s){0.0f, 0.0f, 1.0f});
  float aspectRatio = (float)app->swapChainExtent.width / (float)app->swapChainExtent.height;
  ubo.projection = glms_perspective_rh_zo(glm_rad(45), aspectRatio, 0.01f, 100.0f);

  memcpy(app->uniformBuffersMapped[currentImage], &ubo, sizeof(ubo));
}
void drawFrame() {
  VkResult f_result = vkWaitForFences(app->device, 1, &app->inFlightFences[app->frameIndex], VK_TRUE, UINT32_MAX);
  if (f_result != VK_SUCCESS) {
    throw("failed to wait for fences\n");
  }

  uint32_t imageIndex;
  VkResult result = vkAcquireNextImageKHR(app->device, app->swapChain, UINT32_MAX,
                                          app->presentCompleteSemaphore[app->frameIndex], VK_NULL_HANDLE, &imageIndex);
  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    recreateSwapchain();
    return;
  }

  vkResetFences(app->device, 1, &app->inFlightFences[app->frameIndex]);
  recordCommandBuffer(imageIndex);
  updateUniformBuffer(app->frameIndex);
  vkQueueWaitIdle(app->presentQueue);

  VkPipelineStageFlags waitDestinationStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo submitInfo = {0};
  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submitInfo.waitSemaphoreCount = 1;
  submitInfo.pWaitSemaphores = &app->presentCompleteSemaphore[app->frameIndex];
  submitInfo.pWaitDstStageMask = &waitDestinationStageMask;
  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers = &app->commandBuffers[app->frameIndex];
  submitInfo.signalSemaphoreCount = 1;
  submitInfo.pSignalSemaphores = &app->renderFinishedSemaphore[app->frameIndex];

  vkQueueSubmit(app->graphicsQueue, 1, &submitInfo, app->inFlightFences[app->frameIndex]);
  VkPresentInfoKHR presentInfoKHR = {0};
  presentInfoKHR.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  presentInfoKHR.waitSemaphoreCount = 1;
  presentInfoKHR.pWaitSemaphores = &app->renderFinishedSemaphore[app->frameIndex];
  presentInfoKHR.swapchainCount = 1;
  presentInfoKHR.pSwapchains = &app->swapChain;
  presentInfoKHR.pImageIndices = &imageIndex;

  result = vkQueuePresentKHR(app->presentQueue, &presentInfoKHR);

  if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || app->framebufferResized) {
    recreateSwapchain();
    app->framebufferResized = false;
  }
  app->frameIndex = (app->frameIndex + 1) % FRAMES_IN_FLIGHT;
}
void initVulkan() {
  createMesh(1, 1, NOISE_W, NOISE_H);
  createInstance();
  createSurface();
  pickPhysicalDevice();
  createLogicalDevice();
  createSwapChain();
  createImageViews();
  createDescriptorSetLayout();
  createGraphicsPipeline();
  createCommandPool();
  createDepthResources();
  createTextureImage();
  createTextureSampler();
  createTextureImageView();
  createVertexBuffer(
      &app->vertexBuffer, 
      &app->vertexBufferMemory, 
      app->vertices.element_size, 
      app->vertices.count, 
      app->vertices.data);
  createIndexBuffer();
  createUniformBuffers();
  createDescriptorPools();
  createDescriptorSets(true);
  createCommandBuffers();
  createSyncObjects();
}
void cleanup() {
  cleanupSwapchain();
  vkDestroySurfaceKHR(app->instance, app->surface, NULL);
  vkDestroyDevice(app->device, NULL);
  vkDestroyInstance(app->instance, NULL);
  glfwDestroyWindow(app->window);
  glfwTerminate();
}
void handleInputs(f32 deltaTime){
  static bool octavePress = false;
    u32 keyboardInput = 0;
    float lightSens = 5.0f;
    if(glfwGetKey(app->window, GLFW_KEY_ESCAPE))
      glfwSetWindowShouldClose(app->window, 1);
    if(glfwGetKey(app->window, GLFW_KEY_LEFT_SHIFT)){
      if(glfwGetKey(app->window, GLFW_KEY_W))
        lightPos.x += deltaTime * lightSens;
      if(glfwGetKey(app->window, GLFW_KEY_S))
        lightPos.x -= deltaTime * lightSens;
      if(glfwGetKey(app->window, GLFW_KEY_A))
        lightPos.z += deltaTime * lightSens;
      if(glfwGetKey(app->window, GLFW_KEY_D))
        lightPos.z -= deltaTime * lightSens;
      if(glfwGetKey(app->window, GLFW_KEY_SPACE))
        lightPos.y += deltaTime * lightSens;
      if(glfwGetKey(app->window, GLFW_KEY_C))
        lightPos.y -= deltaTime * lightSens;
    }else{
      if(glfwGetKey(app->window, GLFW_KEY_ESCAPE))
        glfwSetWindowShouldClose(app->window, 1);
      if(glfwGetKey(app->window, GLFW_KEY_W))
        keyboardInput |= KEYBOARD_W;
      if(glfwGetKey(app->window, GLFW_KEY_S))
        keyboardInput |= KEYBOARD_S;
      if(glfwGetKey(app->window, GLFW_KEY_A))
        keyboardInput |= KEYBOARD_A;
      if(glfwGetKey(app->window, GLFW_KEY_D))
        keyboardInput |= KEYBOARD_D;
      if(glfwGetKey(app->window, GLFW_KEY_SPACE))
        keyboardInput |= KEYBOARD_SPACE;
      if(glfwGetKey(app->window, GLFW_KEY_C))
        keyboardInput |= KEYBOARD_C;
    }

    f32 sens = 1.0f;
    if(glfwGetKey(app->window, GLFW_KEY_G)){
      if(glfwGetKey(app->window, GLFW_KEY_LEFT_SHIFT))
        noise_params.gain -= sens * deltaTime * 0.1f;
      else
        noise_params.gain += sens * deltaTime * 0.1f;
    }
    if(glfwGetKey(app->window, GLFW_KEY_F)){
      if(glfwGetKey(app->window, GLFW_KEY_LEFT_SHIFT))
        noise_params.frequency -= sens * deltaTime;
      else
        noise_params.frequency += sens * deltaTime;
    }
    if(glfwGetKey(app->window, GLFW_KEY_O) && !octavePress){
      if(glfwGetKey(app->window, GLFW_KEY_LEFT_SHIFT))
        noise_params.octaves--;
      else
        noise_params.octaves++;
      octavePress = true;
    }
    if(!glfwGetKey(app->window, GLFW_KEY_O))
      octavePress = false;
    if(noise_params.octaves < 0){
      noise_params.octaves = 1;
    }
    if(noise_params.octaves > 16){
      noise_params.octaves = 16;
    }
    
    printf("octaves: %d\nfreq: %f\ngain: %f\n", 
        noise_params.octaves, noise_params.frequency, noise_params.gain);
    printf("cx: %f\ncy: %f\ncz: %f\n", lightPos.x, lightPos.y, lightPos.z);
        
    camera_keyboard_handler(&app->camera, keyboardInput, deltaTime);
}
void mainLoop() {
  while (!glfwWindowShouldClose(app->window)) {
    glfwPollEvents();
    static float lastTime = 0.0f;
    static float deltaTime = 0.0f;

    if(lastTime == 0.0f)
      lastTime = glfwGetTime();
    else{
      deltaTime = glfwGetTime() - lastTime;
      lastTime = glfwGetTime();
    }

    handleInputs(deltaTime);
    drawFrame();
    // printf("%f %f %f\n", app->camera.pos.x, app->camera.pos.y, app->camera.pos.z);
    // createTextureImage();
    // vkDestroyImageView(app->device, app->textureImageView, NULL);
    // vkDestroySampler(app->device, app->textureSampler, NULL);
    // createTextureImageView();
    // createTextureSampler();
    // createDescriptorSets(false);
  }
  vkDeviceWaitIdle(app->device);
  cleanup();
}

int main() {
  app = malloc(sizeof(App));
  app->framebufferResized = false;
  app->inFlightFences = malloc(sizeof(VkFence) * FRAMES_IN_FLIGHT);
  app->presentCompleteSemaphore = malloc(sizeof(VkSemaphore) * FRAMES_IN_FLIGHT);
  app->renderFinishedSemaphore = malloc(sizeof(VkSemaphore) * FRAMES_IN_FLIGHT);
  app->commandBuffers = malloc(sizeof(VkCommandBuffer) * FRAMES_IN_FLIGHT);
  app->uniformBuffers = malloc(sizeof(VkBuffer) * FRAMES_IN_FLIGHT);
  app->uniformBufferMemory = malloc(sizeof(VkDeviceMemory) * FRAMES_IN_FLIGHT);
  app->uniformBuffersMapped = malloc(sizeof(void *) * FRAMES_IN_FLIGHT);
  app->descriptorSets = malloc(sizeof(VkDescriptorSet) * FRAMES_IN_FLIGHT);
  app->frameIndex = 0;
  app->lastTime = 0.0f;
  init_noise_params();
  permutations = permutation_array();
  initWindow();
  initVulkan();
  app->camera = create_camera((vec3s){0.0f,5.0f,-15.0f});
  app->camera.yaw = 90.0f;
  mainLoop();
  return 0;
}

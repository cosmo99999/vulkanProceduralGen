#include <string.h>
#include <stdlib.h>

#ifndef ARRAY_H
#define ARRAY_H
typedef struct {
  int count;
  int capacity;
  size_t element_size;
  void* data;
  // in bytes
} Array;
#endif


Array arr_create(size_t element_size);
Array arr_alloc(size_t element_size, size_t num_elements);
void arr_free(Array* arr);

void arr_push(Array* arr, void* element);
void* arr_get(Array* arr, int index);
void arr_get_copy(Array* arr, int index, void* out);
void* arr_pop(Array* arr, int index);

#if defined(ROZ_DYNAMIC_ARRAY_IMPLEMENTATION) || defined (__INTELLISENSE__)


Array arr_create(size_t element_size){
  return (Array){
    .element_size = element_size,
    .capacity = 8,
    .count = 0,
    .data = malloc(element_size * 8),
  };
}
Array arr_alloc(size_t element_size, size_t num_elements){
  return (Array){
    .element_size = element_size,
    .capacity = num_elements + 1,
    .count = num_elements,
    .data = malloc(element_size * num_elements + 1),
  };
}

void arr_free(Array* arr){
  free(arr->data);
}

void arr_push(Array* arr, void* element){
  if(arr->count + 1 > arr->capacity){
    arr->capacity *= 2;
    arr->data = realloc(arr->data, arr->element_size * arr->capacity);
  }
  char *pos = arr->data + (arr->element_size * arr->count);
  memcpy(pos, element, arr->element_size);
  arr->count++;
}

void arr_get_copy(Array* arr, int index, void* out){
  memcpy(out, (char*)arr->data + (arr->element_size * index), arr->element_size);
}

void* arr_get(Array* arr, int index){
  return (char*)arr->data + (arr->element_size * index);
}

void* arr_pop(Array* arr, int index){
  if(arr->count != 0){
    arr_get(arr, arr->count -1);
    arr->count--;
  }
}

void arr_sort(Array* arr, int (*function)(const void*, const void*)){
  qsort(arr->data, arr->count , arr->element_size , function);
}

#endif


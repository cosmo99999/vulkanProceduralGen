#include <cglm/cglm.h>
#include <cglm/io.h>
#include <cglm/struct.h>
#include <cglm/struct/affine-pre.h>
#include <cglm/struct/affine.h>
#include <cglm/struct/cam.h>
#include <cglm/struct/clipspace/persp_rh_zo.h>
#include <cglm/struct/mat4.h>
#include <cglm/util.h>

typedef struct {
  vec3s pos;
  vec3s front;
  vec3s up;
  vec3s right;
  vec3s worldUp;
  float yaw;
  float pitch;
  float moveSpeed;
  float mouseSens;
} Camera;

typedef enum {
  KEYBOARD_W = (1 << 0),
  KEYBOARD_A = (1 << 1),
  KEYBOARD_S = (1 << 2),
  KEYBOARD_D = (1 << 3),
  KEYBOARD_SPACE = (1 << 4),
  KEYBOARD_C = (1 << 5),
} KEYBOARD_INPUT;

void camera_update(Camera* c){
  vec3s front = {0};
  front.x = cosf(glm_rad(c->yaw)) * cosf(glm_rad(c->pitch));
  front.y = sinf(glm_rad(c->pitch));
  front.z = sin(glm_rad(c->yaw)) * cosf(glm_rad(c->pitch));
  front = glms_normalize(front);
  c->front = front;
  c->right = glms_normalize(glms_cross(c->front, c->worldUp));
  c->up = glms_normalize(glms_cross(c->right, c->front));
}

void camera_keyboard_handler(Camera* c, uint32_t keyboardInput, float deltaTime){
  float velocity = deltaTime * c->moveSpeed;
  vec3s distance = glms_vec3_scale(c->front, velocity);

  if(keyboardInput & KEYBOARD_W){
    vec3s distance = glms_vec3_scale(c->front, velocity);
    c->pos = glms_vec3_add(c->pos, distance);
  }
  if(keyboardInput & KEYBOARD_S){
    vec3s distance = glms_vec3_scale(c->front, velocity);
    c->pos = glms_vec3_sub(c->pos, distance);
  }
  if(keyboardInput & KEYBOARD_D){
    vec3s distance = glms_vec3_scale(c->right, velocity);
    c->pos = glms_vec3_add(c->pos, distance);
  }
  if(keyboardInput & KEYBOARD_A){
    vec3s distance = glms_vec3_scale(c->right, velocity);
    c->pos = glms_vec3_sub(c->pos, distance);
  }
  if(keyboardInput & KEYBOARD_SPACE){
    vec3s distance = glms_vec3_scale(c->up, velocity);
    c->pos = glms_vec3_add(c->pos, distance);
  }
  if(keyboardInput & KEYBOARD_C){
    vec3s distance = glms_vec3_scale(c->up, velocity);
    c->pos = glms_vec3_sub(c->pos, distance);
  }
  camera_update(c);
}

void camera_mouse_handler(Camera* c, double xoffset, float yoffset)
{
  xoffset *= c->mouseSens;
  yoffset *= c->mouseSens;

  c->yaw += xoffset;
  c->pitch -= yoffset;

  if (c->pitch > 89.0f)
      c->pitch = 89.0f;
  if (c->pitch < -89.0f)
      c->pitch = -89.0f;

  camera_update(c);
}

Camera create_camera(vec3s pos){
  Camera c = {
    .pos =  	 pos,
    .front =	 (vec3s){{0.0f, 0.0f, 1.0f}},
    .up =   	 (vec3s){{0.0f, 1.0f, 0.0f}},
    .worldUp =  (vec3s) {{0.0f, 1.0f, 0.0f}},
    .right = 	 (vec3s){{0.0f, 0.0f, 1.0f}},
    .yaw = -90.0f,
    .pitch = 0.0f,
    .moveSpeed = 10.0f,
    .mouseSens = 0.05f,
  };
  camera_update(&c);
  return c;
}

mat4s camera_view_matrix(Camera*c){
  vec3s center =  glms_vec3_add(c->pos, c->front);
  return glms_lookat(c->pos,center, c->up);
}



#ifndef CAMERA_H
#define CAMERA_H

#include "matrix.h"

#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------------------------
// 3D Perspective Camera
// -----------------------------------------------------------------------------
typedef struct Camera3D {
    struct Vec3 position;
    struct Vec3 target;
    struct Vec3 up;
    float fov;
    float nearPlane;
    float farPlane;
    float aspectRatio;
    struct mat4 view;
    struct mat4 proj;
    struct mat4 viewProj;
} Camera3D;

Camera3D camera3d_create(struct Vec3 position, struct Vec3 target, struct Vec3 up, float fov, float aspectRatio, float nearPlane, float farPlane);
void camera3d_update(Camera3D* cam, struct Vec3 position, struct Vec3 target, struct Vec3 up, float aspectRatio);
void camera3d_set_perspective(Camera3D* cam, float fov, float aspectRatio, float nearPlane, float farPlane);

// First-person & Third-person 3D camera controller helpers (yaw/pitch in degrees, Y-up)
struct Vec3 camera3d_get_forward(float yawDeg, float pitchDeg);
struct Vec3 camera3d_get_right(float yawDeg);
void camera3d_update_first_person(Camera3D* cam, struct Vec3 eyePos, float yawDeg, float pitchDeg, float aspectRatio);
void camera3d_update_third_person(Camera3D* cam, struct Vec3 targetPos, float yawDeg, float pitchDeg,
                                  float distance, float shoulderOffset, float minGroundY, float aspectRatio);

// -----------------------------------------------------------------------------
// 2D Normalized Orthographic Camera
// -----------------------------------------------------------------------------
typedef struct Camera2D {
    float aspectRatio;
    struct mat4 view;
    struct mat4 proj;
    struct mat4 viewProj;
} Camera2D;

Camera2D camera2d_create(float aspectRatio);
void camera2d_update(Camera2D* cam, float aspectRatio);

// -----------------------------------------------------------------------------
// 2D Pixel-Space UI Camera (0..Width, 0..Height)
// -----------------------------------------------------------------------------
typedef struct CameraUI {
    float width;
    float height;
    struct mat4 view;
    struct mat4 proj;
    struct mat4 viewProj;
} CameraUI;

CameraUI cameraui_create(float width, float height);
void cameraui_update(CameraUI* cam, float width, float height);

#ifdef __cplusplus
}
#endif

#endif // CAMERA_H


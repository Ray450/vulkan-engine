#include "camera.h"
#include "../graphics/vulkan/vulkan_core.h"

#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------------------------
// 3D Perspective Camera
// -----------------------------------------------------------------------------

Camera3D camera3d_create(struct Vec3 position, struct Vec3 target, struct Vec3 up, float fov, float aspectRatio, float nearPlane, float farPlane) {
    Camera3D cam;
    cam.position = position;
    cam.target = target;
    cam.up = up;
    cam.fov = (fov > 0.0f) ? fov : 45.0f;
    cam.nearPlane = (nearPlane > 0.0f) ? nearPlane : 0.1f;
    cam.farPlane = (farPlane > cam.nearPlane) ? farPlane : 10.0f;
    cam.aspectRatio = (aspectRatio > 0.0f) ? aspectRatio : 1.0f;

    camera3d_update(&cam, position, target, up, cam.aspectRatio);
    return cam;
}

void camera3d_update(Camera3D* cam, struct Vec3 position, struct Vec3 target, struct Vec3 up, float aspectRatio) {
    if (!cam) return;

    cam->position = position;
    cam->target = target;
    cam->up = up;
    if (aspectRatio > 0.0f) {
        cam->aspectRatio = aspectRatio;
    }

    cam->view = createLookAtMatrix(position, target, up);

    float fovRad = (cam->fov > 3.15f) ? degreesToRadians(cam->fov) : cam->fov;
    if (fovRad <= 0.0f) fovRad = degreesToRadians(45.0f);
    if (cam->nearPlane <= 0.0f) cam->nearPlane = 0.1f;
    if (cam->farPlane <= cam->nearPlane) cam->farPlane = 10.0f;

    cam->proj = createPerspectiveMatrix(fovRad, cam->aspectRatio, cam->nearPlane, cam->farPlane);
    cam->proj = invertYAxis(cam->proj);

    cam->viewProj = mat4_mul(cam->proj, cam->view);

    // Keep legacy g_camera mirror in sync as fallback for unmigrated components
    g_camera.view = cam->view;
    g_camera.proj = cam->proj;
}

void camera3d_set_perspective(Camera3D* cam, float fov, float aspectRatio, float nearPlane, float farPlane) {
    if (!cam) return;
    cam->fov = (fov > 0.0f) ? fov : 45.0f;
    cam->aspectRatio = (aspectRatio > 0.0f) ? aspectRatio : 1.0f;
    cam->nearPlane = (nearPlane > 0.0f) ? nearPlane : 0.1f;
    cam->farPlane = (farPlane > cam->nearPlane) ? farPlane : 10.0f;

    camera3d_update(cam, cam->position, cam->target, cam->up, cam->aspectRatio);
}

struct Vec3 camera3d_get_forward(float yawDeg, float pitchDeg) {
    float yaw   = degreesToRadians(yawDeg);
    float pitch = degreesToRadians(clampf(pitchDeg, -89.0f, 89.0f));
    float cp = cosf(pitch);
    return normalizeVec3(vec3(sinf(yaw) * cp, sinf(pitch), -cosf(yaw) * cp));
}

struct Vec3 camera3d_get_right(float yawDeg) {
    float yaw = degreesToRadians(yawDeg);
    return normalizeVec3(vec3(cosf(yaw), 0.0f, sinf(yaw)));
}

void camera3d_update_first_person(Camera3D* cam, struct Vec3 eyePos, float yawDeg, float pitchDeg, float aspectRatio) {
    if (!cam) return;
    struct Vec3 fwd = camera3d_get_forward(yawDeg, pitchDeg);
    struct Vec3 target = addVec3(eyePos, fwd);
    camera3d_update(cam, eyePos, target, vec3(0.0f, 1.0f, 0.0f), aspectRatio);
}

void camera3d_update_third_person(Camera3D* cam, struct Vec3 targetPos, float yawDeg, float pitchDeg,
                                  float distance, float shoulderOffset, float minGroundY, float aspectRatio) {
    if (!cam) return;
    if (distance < 0.25f) distance = 0.25f;

    struct Vec3 fwd   = camera3d_get_forward(yawDeg, pitchDeg);
    struct Vec3 right = camera3d_get_right(yawDeg);

    struct Vec3 pivot = addVec3(targetPos, vec3(right.x * shoulderOffset, 0.0f, right.z * shoulderOffset));
    struct Vec3 eye   = subtractVec3(pivot, vec3(fwd.x * distance, fwd.y * distance, fwd.z * distance));
    if (eye.y < minGroundY) {
        eye.y = minGroundY;
    }

    camera3d_update(cam, eye, pivot, vec3(0.0f, 1.0f, 0.0f), aspectRatio);
}

// -----------------------------------------------------------------------------
// 2D Normalized Orthographic Camera
// -----------------------------------------------------------------------------

Camera2D camera2d_create(float aspectRatio) {
    Camera2D cam;
    camera2d_update(&cam, aspectRatio);
    return cam;
}

void camera2d_update(Camera2D* cam, float aspectRatio) {
    if (!cam) return;

    cam->aspectRatio = (aspectRatio > 0.0f) ? aspectRatio : 1.0f;
    cam->view = createLookAtMatrix(
        (struct Vec3){0.0f, 0.0f, 1.0f},
        (struct Vec3){0.0f, 0.0f, 0.0f},
        (struct Vec3){0.0f, 1.0f, 0.0f}
    );
    cam->proj = createOrthographicMatrix(
        -1.0f * cam->aspectRatio, 1.0f * cam->aspectRatio, -1.0f, 1.0f,
        1.0f, -1.0f
    );
    cam->viewProj = mat4_mul(cam->proj, cam->view);
}

// -----------------------------------------------------------------------------
// 2D Pixel-Space UI Camera (0..Width, 0..Height)
// -----------------------------------------------------------------------------

CameraUI cameraui_create(float width, float height) {
    CameraUI cam;
    cameraui_update(&cam, width, height);
    return cam;
}

void cameraui_update(CameraUI* cam, float width, float height) {
    if (!cam) return;

    cam->width = width;
    cam->height = height;
    cam->view = mat4_identity();
    cam->proj = createOrthographicMatrix(
        0.0f, width,
        0.0f, height,
        -1.0f, 1.0f
    );
    cam->viewProj = mat4_mul(cam->proj, cam->view);
}

#ifdef __cplusplus
}
#endif

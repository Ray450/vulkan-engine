#ifndef MATRIX_H
#define MATRIX_H

#include <math.h>

#define PI 3.14159265358979323846


struct Vec2 {
    float x;
    float y;
};

struct Vec3 {
    float x;
    float y;
    float z;
};

struct Vec4 {
    // float x;
    // float y;
    // float z;
    // float w;

    union {
        struct { float x, y, z, w; };  // Generic names
        struct { float r, g, b, a; };  // Color-specific names
    };

};

// Define your C struct for mat4 and UniformBufferObject
struct mat4 {
    float elements[16]; // 1D array for column-major layout
};

struct Vec2 vec2(float x, float y);
struct Vec3 vec3(float x, float y, float z);
struct Vec4 vec4(float x, float y, float z, float w);

// Vec2 operations (2D only — keep in sync with existing matrix.cpp helpers)
struct Vec2 addVec2(struct Vec2 a, struct Vec2 b);
struct Vec2 subtractVec2(struct Vec2 a, struct Vec2 b);
float      dotVec2(struct Vec2 a, struct Vec2 b);
float      crossVec2(struct Vec2 a, struct Vec2 b);   // 2D scalar cross: a.x*b.y - a.y*b.x
struct Vec2 rotateVec2(struct Vec2 v, float angle);
float      magnitudeVec2(struct Vec2 v);
float      magnitudeSqVec2(struct Vec2 v);
struct Vec2 normalizeVec2(struct Vec2 v);
// In-place normalize; returns previous length (matches old Vector2D Normalise)
float      normalizeVec2_inplace(struct Vec2* v);

// Vec3 operations
struct Vec3 addVec3(struct Vec3 a, struct Vec3 b);
struct Vec3 subtractVec3(struct Vec3 a, struct Vec3 b);
float      magnitudeVec3(struct Vec3 v);
struct Vec3 normalizeVec3(struct Vec3 v);
float      normalizeVec3_inplace(struct Vec3* v);
struct Vec3 crossVec3(struct Vec3 a, struct Vec3 b);
float      dotVec3(struct Vec3 a, struct Vec3 b);

// Core matrix functions
struct mat4 mat4_create_diagonal(float n);
struct mat4 mat4_identity();
struct mat4 mat4_mul(struct mat4 a, struct mat4 b);
struct mat4 mat4_transpose(struct mat4 m);
struct Vec3 mat4_mul_vec3(struct mat4 m, struct Vec3 v);
struct Vec3 mat4_mul_vec3_normal(struct mat4 m, struct Vec3 v);

float degreesToRadians(float degrees);

float radiansToDegrees(float radians);

// Transformation functions
struct mat4 mat4_translate(struct mat4 inputMatrix, struct Vec3 v);
struct mat4 mat4_rotate(struct mat4 inputMatrix, float angle, struct Vec3 axis);
struct mat4 mat4_scale(struct mat4 inputMatrix, struct Vec3 v);
struct mat4 invertYAxis(struct mat4 matrix);

// Projection functions
struct mat4 createLookAtMatrix(struct Vec3 eye, struct Vec3 center, struct Vec3 up);
struct mat4 createPerspectiveMatrix(float fov, float aspectRatio, float near, float far);
struct mat4 createOrthographicMatrix(float left, float right, float bottom, float top, float near, float far);

// Utility functions
// void translate(GraphicsObject* object, float x, float y, float z);
// void rotate(GraphicsObject* object, float angle, float x, float y, float z);

// Pure math transformation functions (no GraphicsObject dependency)
struct mat4 translateMatrix(struct mat4 inputMatrix, float x, float y, float z);
struct mat4 rotateMatrix(struct mat4 inputMatrix, float angle, float x, float y, float z);
struct mat4 scaleMatrix(struct mat4 inputMatrix, float x, float y, float z);

// Math Utility functions
float sign(float x);
float frand(float x);
void swapf(float *a, float *b);
float clampf(float x, float min, float max);
float wrapf(float x, float min, float max);
float Pi();
float TwoPi();
float RadiansToDegrees(float rad);
float DegreesToRadians(float deg);

#endif
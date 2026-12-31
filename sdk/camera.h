// Optional helpers for ML_CAMERA_VIEW. Y is up. Positive roll tilts the scene clockwise.
#pragma once
#include "modloader.h"
#include <math.h>

// World directions of screen right, screen up and the centre ray.
static inline void MLCameraAxes(const MLCameraView* v, double right[3], double up[3], double forward[3]) {
    double s = sin(v->yaw), c = cos(v->yaw), p = sin(v->pitch), q = cos(v->pitch);
    double a = cos(v->roll), b = sin(v->roll);
    right[0] = c*a - s*p*b; right[1] = q*b; right[2] = s*a + c*p*b;
    up[0] = -c*b - s*p*a;   up[1] = q*a;    up[2] = -s*b + c*p*a;
    forward[0] = s*q;       forward[1] = p; forward[2] = -c*q;
}

// Translate in camera-local metres before adding the yaw, pitch and roll offsets in radians.
static inline void MLCameraOffset(MLCameraView* v, double right, double up, double forward,
                                  float yaw, float pitch, float roll) {
    double r[3], u[3], f[3];
    MLCameraAxes(v, r, u, f);
    for (int i = 0; i < 3; ++i) v->position[i] += right*r[i] + up*u[i] + forward*f[i];
    v->yaw += yaw; v->pitch += pitch; v->roll += roll;
}

// A label anchor in viewport pixels, origin top left. Return 0 for clipped points. No occlusion test.
static inline int MLCameraProject(const MLCameraView* v, const double world[3], int width, int height, float xy[2]) {
    if (!v || !world || !xy || width <= 0 || height <= 0 || !(v->fov_deg > 0 && v->fov_deg < 180)) return 0;
    double r[3], u[3], f[3], x = 0, y = 0, z = 0;
    MLCameraAxes(v, r, u, f);
    for (int i = 0; i < 3; ++i) {
        double d = world[i] - v->position[i];
        x += d*r[i]; y += d*u[i]; z += d*f[i];
    }
    if (!(z > 0 && z >= v->near_m)) return 0;
    double scale = 0.5 * height / (z * tan(v->fov_deg * 0.008726646259971648));
    x = 0.5*width + x*scale; y = 0.5*height - y*scale;
    if (!(x >= 0 && x < width && y >= 0 && y < height)) return 0;
    xy[0] = (float)x; xy[1] = (float)y;
    return 1;
}

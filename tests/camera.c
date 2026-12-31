// Compile as C, like an SDK client. No game or loader needed.
#include "../sdk/camera.h"
#include <assert.h>

int main(void) {
    MLCameraView v = {0};
    v.fov_deg = 90;
    v.near_m = 0.1f;
    double point[] = {1, 0, -2};
    float pixel[2];
    assert(MLCameraProject(&v, point, 1600, 900, pixel));
    assert(pixel[0] == 1025 && pixel[1] == 450);
    v.roll = 1.57079633f;
    assert(MLCameraProject(&v, point, 1600, 900, pixel));
    assert(fabs(pixel[0] - 800) < .001 && fabs(pixel[1] - 675) < .001);
    double hidden[][3] = {{0,0,1}, {0,0,-.01}, {0,5,-1}, {NAN,0,-2}};
    for (int i = 0; i < 4; ++i) assert(!MLCameraProject(&v, hidden[i], 1600, 900, pixel));
    assert(fabs(pixel[1] - 675) < .001);
    MLCameraOffset(&v, 1, 2, 3, .5f, -.25f, -.1f);
    assert(fabs(v.position[0]+2) < .001 && fabs(v.position[1]-1) < .001 && v.position[2] == -3);
    assert(v.yaw == .5f && v.pitch == -.25f && fabs(v.roll - 1.47079633) < .001);
    double r[3], u[3], f[3];
    MLCameraAxes(&v, r, u, f);
    for (int i = 0; i < 3; ++i) point[i] = v.position[i] + f[i]*4;
    assert(MLCameraProject(&v, point, 1600, 900, pixel));
    assert(fabs(pixel[0]-800) < .001 && fabs(pixel[1]-450) < .001);
    return 0;
}

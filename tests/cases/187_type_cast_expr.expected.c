#include <stdio.h>
#include <stdlib.h>

static void _bnl_div_zero(int line) {
    fprintf(stderr, "--- bhul (1) ---\nLine %d:1    shunno diye bhag kora jabe na.\n", line);
    exit(1);
}

static float _bnl_div_float(float a, float b, int line) {
    if (b == 0.0f) _bnl_div_zero(line);
    return a / b;
}

int gol(float x) {
    return (int)(x + 0.5);
}

float gor(int jog, int n) {
    return _bnl_div_float((float)jog, n, 7);
}

int main(void) {
    int nums[3] = {10, 20, 35};
    float i = 1.9;
    int x = 9;
    int *p = &x;
    printf("%d\n", nums[(int)i]);
    printf("%d %d\n", gol(2.6), gol(2.4));
    printf("%.2f\n", gor(10, 4));
    printf("%.3f\n", (float)x / 2);
    printf("%.2f\n", (float)*p / 2);
    printf("%d\n", -(int)i);
    printf("%d\n", (int)(float)x);
    printf("%d\n", x + 1);
    if ((int)i == 1) {
        printf("mile geche\n");
    }
    return 0;
}

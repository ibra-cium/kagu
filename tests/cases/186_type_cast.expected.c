#include <stdio.h>
#include <stdlib.h>

static void _bnl_div_zero(int line) {
    fprintf(stderr, "--- bhul (1) ---\nLine %d:1    shunno diye bhag kora jabe na.\n", line);
    exit(1);
}

static int _bnl_div_int(int a, int b, int line) {
    if (b == 0) _bnl_div_zero(line);
    return a / b;
}

static float _bnl_div_float(float a, float b, int line) {
    if (b == 0.0f) _bnl_div_zero(line);
    return a / b;
}

int main(void) {
    int a = 7;
    int b = 2;
    float d = 3.99;
    char c = 'A';
    printf("%d\n", _bnl_div_int(a, b, 7));
    printf("%.2f\n", _bnl_div_float((float)a, b, 8));
    printf("%.2f\n", (float)_bnl_div_int(a, b, 9));
    printf("%d\n", (int)d);
    printf("%d\n", (int)-2.75);
    printf("%d\n", (int)c);
    printf("%c\n", (char)66);
    printf("%c\n", (char)(c + 2));
    printf("%.2f\n", (float)c);
    printf("%c\n", (char)67.9);
    return 0;
}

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

int main(void) {
    float d = 3.7;
    float a = 0.1;
    float b = 0.2;
    float c = 0.3;
    int n = 3;
    int x = 7;
    float h = 2.5;
    if (d > 3.5) {
        printf("boro\n");
    } else {
        printf("chhoto\n");
    }
    if (d > 3 && d < 4) {
        printf("majhe\n");
    }
    if (a + b == c) {
        printf("soman\n");
    }
    if (!(d < 3.5)) {
        printf("thik\n");
    }
    if (d != 3.7) {
        printf("float ar double alada\n");
    }
    printf("%.6f\n", _bnl_div_float(d, n, 15));
    x = _bnl_div_float(x, h, 16);
    printf("%d\n", x);
    return 0;
}

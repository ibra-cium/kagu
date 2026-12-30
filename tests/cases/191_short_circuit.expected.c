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

int dak() {
    printf("dak ");
    return 1;
}

int main(void) {
    int x = 0;
    int *p = NULL;
    if (x != 0 && _bnl_div_int(10, x, 10) > 1) {
        printf("bhul\n");
    } else {
        printf("nirapod 1\n");
    }
    if (x == 0 || _bnl_div_int(10, x, 11) > 1) {
        printf("nirapod 2\n");
    }
    if (p != NULL && (*p) > 1) {
        printf("bhul\n");
    } else {
        printf("nirapod 3\n");
    }
    if (x == 1 && dak() == 1) {
        printf("bhul\n");
    }
    if (x == 0 && dak() == 1) {
        printf("ek bar\n");
    }
    return 0;
}

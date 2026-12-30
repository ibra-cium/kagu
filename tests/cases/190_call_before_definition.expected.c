#include <stdio.h>

float ordhek(int a);
int bijor(int n);

float bhag_fol(int a) {
    return ordhek(a) + 1;
}

float ordhek(int a) {
    return a / 2 + 0.5;
}

int jor(int n) {
    if (n == 0) {
        return 1;
    } else {
        return bijor(n - 1);
    }
}

int bijor(int n) {
    if (n == 0) {
        return 0;
    } else {
        return jor(n - 1);
    }
}

int main(void) {
    printf("%.2f\n", bhag_fol(6));
    printf("%d %d\n", jor(10), bijor(10));
    return 0;
}

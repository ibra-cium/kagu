#include <stdio.h>

int katao(float v) {
    return v;
}

float banao(int v) {
    return v;
}

int dekha(float v) {
    printf("%.2f\n", v);
    return 0;
}

int main(void) {
    printf("%d\n", katao(2.9));
    printf("%.2f\n", banao(3));
    dekha(5);
    return 0;
}

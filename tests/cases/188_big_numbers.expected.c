#include <stdio.h>

int main(void) {
    int lokkho = 1234567;
    int boro = 2147483647;
    float dam = 1234.5678;
    float pi = 3.14;
    printf("%d\n", lokkho);
    printf("%d\n", boro);
    printf("%d\n", lokkho + 1000001);
    printf("%.4f\n", dam);
    printf("%.2f\n", pi);
    return 0;
}

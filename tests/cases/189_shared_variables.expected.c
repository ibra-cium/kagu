#include <stdio.h>
#include <string.h>

int gonona;
float mot;
char naam[100];
int nums[3];
int *p;

int barao(int koto) {
    gonona += koto;
    mot += 1.5;
    nums[2] = gonona;
    strncpy(naam, "Mim", 99);
    naam[99] = '\0';
    *p = 99;
    return gonona;
}

int nijer() {
    int gonona = 1000;
    return gonona;
}

int main(void) {
    gonona = 5;
    strncpy(naam, "Rafi", 99);
    naam[99] = '\0';
    nums[0] = 10;
    nums[1] = 20;
    int x = 3;
    p = &x;
    int alada = 1;
    printf("%d %s\n", gonona, naam);
    barao(2);
    barao(3);
    printf("%d %.2f %s\n", gonona, mot, naam);
    printf("%d %d %d\n", nums[0], nums[1], nums[2]);
    printf("%d %d %d %d\n", x, nijer(), gonona, alada);
    return 0;
}

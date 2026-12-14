#ifndef RANDOMIZER_H
#define RANDOMIZER_H
#include <stdbool.h>
typedef struct Bags {
    int *bag1;
    int *bag2;
    int size;
    bool lisaBag;
    int bagsUsed;
} Bags;
int getNextMino(int *bag, int size);
int *createBag(int size, bool extraT);
Bags *createBags(void);
Bags *createBagsDoubleT(bool doubleT);
void forceFirstMino(Bags *bags, int mino);
void freeBag(int *bag);
void freeBags(Bags *bags);
void shuffle(int *bag, int size);
void swap(int *pos1, int *pos2);
void refreshBags(Bags *bags);
int peekBag(Bags *bags, int offset);
#endif

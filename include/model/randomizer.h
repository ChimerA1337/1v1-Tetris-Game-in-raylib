#ifndef RANDOMIZER_H
#define RANDOMIZER_H

#include <stdbool.h>

typedef struct Bags {
    int *bag1;
    int *bag2;
    int size;      // BAG_SIZE normally, 8 for Lisa's double-T bag
    bool lisaBag;  // Lisa: first 3 bags are standard 7-bags, then 8-bags
    int bagsUsed;  // how many bags have been completed (refreshBags calls)
} Bags;

int getNextMino(int *bag, int size);


int *createBag(int size, bool extraT);
Bags *createBags(void);
Bags *createBagsDoubleT(bool doubleT); // Lisa: starts as 7-bag, upgrades to 8-bag after 3 bags
void forceFirstMino(Bags *bags, int mino); // next getNextMino returns this
void freeBag(int *bag);
void freeBags(Bags *bags);
void shuffle(int *bag, int size);
void swap(int *pos1, int *pos2);
void refreshBags(Bags *bags);

void printBags(Bags *bags);

int peekBag(Bags *bags, int offset);


#endif
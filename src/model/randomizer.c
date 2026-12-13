#include <stdlib.h>
#include "model/randomizer.h"
#include <stdio.h>
#include "shared/definitions.h"

int *createBag(int size, bool extraT) {
    int *bag = malloc(sizeof(*bag) * size);
    for(int i = 0; i < BAG_SIZE; i++) bag[i] = i+1;
    if (size > BAG_SIZE) bag[BAG_SIZE] = extraT ? T_MINO : 0; // Lisa's 8-bag: a second T piece
    for(int i = BAG_SIZE + 1; i < size; i++) bag[i] = 0;
    return bag;
}

static Bags *createBagsSize(int size, bool extraT) {
    Bags *bags = malloc(sizeof(Bags));
    bags->size = size;
    bags->lisaBag = false;
    bags->bagsUsed = 0;
    bags->bag1 = createBag(size, extraT);
    bags->bag2 = createBag(size, extraT);
    shuffle(bags->bag1, size);
    shuffle(bags->bag2, size);
    return bags;
}

Bags *createBags() {
    return createBagsSize(BAG_SIZE, false);
}

// Lisa: starts with a standard 7-bag; refreshBags upgrades to the 8-bag
// (second T piece) once 3 bags have been used.
Bags *createBagsDoubleT(bool doubleT) {
    Bags *bags = createBagsSize(BAG_SIZE, false);
    bags->lisaBag = doubleT;
    return bags;
}

// Make the next drawn mino a specific one: swap it to the front of bag1.
void forceFirstMino(Bags *bags, int mino) {
    for (int i = 0; i < bags->size; i++)
        if (bags->bag1[i] == mino) { swap(&bags->bag1[0], &bags->bag1[i]); return; }
}

void freeBags(Bags *bags) {
    if (bags == NULL) return;
    freeBag(bags->bag1);
    freeBag(bags->bag2);
    free(bags);
}

void freeBag(int *bag) {
    free(bag);
}

void refreshBags(Bags *bags) {
    bags->bagsUsed++;
    if (bags->lisaBag && bags->bagsUsed == 3 && bags->size == BAG_SIZE) {
        // Lisa's passive: after 3 standard 7-bags, switch to the 8-bag
        free(bags->bag1);
        free(bags->bag2);
        bags->size = BAG_SIZE + 1;
        bags->bag1 = createBag(bags->size, true);
        bags->bag2 = createBag(bags->size, true);
        shuffle(bags->bag1, bags->size);
        shuffle(bags->bag2, bags->size);
        return;
    }
    int *tempBag = bags->bag1;
    bags->bag1 = bags->bag2;
    bags->bag2 = tempBag;

    for (int i = 0; i < BAG_SIZE; i++) bags->bag2[i] = i+1;
    if (bags->size > BAG_SIZE) bags->bag2[BAG_SIZE] = T_MINO;
    for (int i = BAG_SIZE + 1; i < bags->size; i++) bags->bag2[i] = 0;
    shuffle(bags->bag2, bags->size);
}

int getNextMino(int *bag, int size) {
    for(int i = 0; i < size; i++) {
        if(bag[i] != 0) {
            int nextMino = bag[i];
            bag[i] = 0;
            return nextMino;
        }
    }
    return 0;
}

// Apparently you need to do it this way with the swaps, some Fischer Yates technology thing
void shuffle(int *bag, int size) {
    for (int i = size-1; i > 0; i--) swap(&bag[i], &bag[rand() % (i+1)]);
}

void swap(int *pos1, int *pos2) {
    int temp = *pos1;
    *pos1 = *pos2;
    *pos2 = temp;
}

void printBags(Bags *bags) {
    printf("\nbag1: \n");
    for(int i = 0; i < bags->size; i++) printf("%d, ", bags->bag1[i]);
    printf("\nbag2: \n");
    for(int i = 0; i < bags->size; i++) printf("%d, ", bags->bag2[i]);
}

int peekBag(Bags *bags, int offset) {
    int found = 0;
    for (int i = 0; i < bags->size; i++) {
        if (bags->bag1[i] != 0) {
            if (found == offset) return bags->bag1[i]-1;
            found++;
        }
    }
    for (int i = 0; i < bags->size; i++) {
        if (bags->bag2[i] != 0) {
            if (found == offset) return bags->bag2[i]-1;
            found++;
        }
    }
    return 0;
}
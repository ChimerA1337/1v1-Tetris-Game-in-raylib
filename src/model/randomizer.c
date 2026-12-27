#include <stdlib.h>
#include "model/randomizer.h"
#include <stdio.h>
#include "shared/definitions.h"
int *createBag(int size, bool extraT) {
    int *bag = malloc(sizeof(*bag) * size);
    for(int i = 0; i < BAG_SIZE; i++) bag[i] = i+1;
    if (size > BAG_SIZE) bag[BAG_SIZE] = extraT ? T_MINO : 0;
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
Bags *createBagsDoubleT(bool doubleT) {
    Bags *bags = createBagsSize(BAG_SIZE, false);
    bags->lisaBag = doubleT;
    return bags;
}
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
        int newSize = bags->size + 1;
        int *kept = realloc(bags->bag2, sizeof(*kept) * newSize);
        kept[BAG_SIZE] = 0;
        free(bags->bag1);
        bags->bag1 = kept;
        bags->bag2 = createBag(newSize, true);
        shuffle(bags->bag2, newSize);
        bags->size = newSize;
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
void shuffle(int *bag, int size) {
    for (int i = size-1; i > 0; i--) swap(&bag[i], &bag[rand() % (i+1)]);
}
void swap(int *pos1, int *pos2) {
    int temp = *pos1;
    *pos1 = *pos2;
    *pos2 = temp;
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

#include "myk.h"
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>


int main(int argc, char* argv[]) {
    MykGameObject* a = newMykGameObject("a", NULL);
    MykGameObject* b = newMykGameObject("b", NULL);
    MykGameObject* c = newMykGameObject("c", NULL);
    if (a && b && c) {
        printf("Created two MykGameObject\n");
        printf("%s %s\n", a->getName(a), a->getTexturesHead(a)->imgPath);
        printf("%s %s\n", b->getName(b), b->getTexturesHead(b)->imgPath);
        MykGameObject* t = GLOBAL_P_MKYGAMEOBJ_TAIL->prev->next->prev->prev->next->data;
        printf("%s %s\n", t->getName(t), t->getTexturesHead(t)->imgPath);
    }
    const int ret = myk_start();
    myk_quit();
    return ret;
}

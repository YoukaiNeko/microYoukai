#include "myk.h"
#include <libintl.h>
#include <stdio.h>


int main(int argc, char* argv[]) {
    MykGameObject* a = newMykGameObject("a", "b");
    if (a)
    printf("%s %s\n", a->getName(a), a->getTexturesHead(a)->imgPath);
    return myk_start();
}

#include "myk_object.h"
#include <stdio.h>
#include <stdlib.h>

/* Global head of the game object list */

static myk_game_objects null_head = {NULL, NULL, NULL};

myk_game_objects* GLOBAL_P_MYKGAMEOBJ_HEAD = &null_head;
myk_game_objects* GLOBAL_P_MKYGAMEOBJ_TAIL = &null_head;

void FREE_GLOBAL_MYKGAMEOBJ_LINKEDLIST() {
    myk_game_objects* node = GLOBAL_P_MYKGAMEOBJ_HEAD->next;
    while (node) {
        myk_game_objects* next = node->next;
        printf("freeing node: %s \n", node->data->getName(node->data));
        delMykGameObject(node->data);
        free(node);
        node = next;
    }
}
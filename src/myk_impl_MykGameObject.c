/*
 * myk_object.c
 * Implementation of MykGameObject and its default methods.
 * All internal functions use the prefix "impl_mykGameObject".
 */

#include "myk_object.h"
#include <stdlib.h>   // calloc, free
#include <string.h>   // strdup


/* Global head of the game object list (as in original code) */
myk_game_objects GLOBAL_MYKGAMEOBJ_HEAD;

/* ---------- Position setters ---------- */
static void impl_mykGameObjectSetPosX(SELF, double newX) {
    if (self) self->_posX = newX;
}
static void impl_mykGameObjectSetPosY(SELF, double newY) {
    if (self) self->_posY = newY;
}
static void impl_mykGameObjectSetPosZ(SELF, double newZ) {
    if (self) self->_posZ = newZ;
}

/* ---------- Position getters ---------- */
static double impl_mykGameObjectGetPosX(SELF) {
    return self ? self->_posX : 0.0;
}
static double impl_mykGameObjectGetPosY(SELF) {
    return self ? self->_posY : 0.0;
}
static double impl_mykGameObjectGetPosZ(SELF) {
    return self ? self->_posZ : 0.0;
}

/* ---------- Name getter ---------- */
static char* impl_mykGameObjectGetName(SELF) {
    return self ? self->_name : NULL;
}

/* ---------- Texture list head getter ---------- */
static myk_game_textures* impl_mykGameObjectGetTexturesHead(SELF) {
    return self ? self->_textures_head : NULL;
}

/* ---------- Texture operations (stubs) ---------- */
static int impl_mykGameObjectSetTexture(SELF, const int index) {
    (void)self; (void)index;
    return -1;   /* not implemented yet */
}
static int impl_mykGameObjectAddTexture(SELF, myk_game_textures* newTexture) {
    (void)self; (void)newTexture;
    return -1;   /* not implemented yet */
}

/* ---------- Constructor ---------- */
MykGameObject* newMykGameObject(const char* name, const char* texturesImgPath) {
    MykGameObject* obj = calloc(1, sizeof(MykGameObject));
    myk_game_textures* node = NULL;
    if (!obj) goto FAILED;
    /* Name is mandatory; return NULL if missing */
    if (!name) goto FAILED;
    obj->_name = strdup(name);
    if (!obj->_name) goto FAILED;
    /* Allocate a texture node */
    node = calloc(1, sizeof(myk_game_textures));
    if (!node) goto FAILED;
    /* Create a default texture node if no path is given */
    if (!texturesImgPath) {
        /* Duplicate the default texture path (defined in myk_object.h) */
        node->imgPath = strdup(MYK_DEFAULT_TEXTURE_PATH);
    } else { node->imgPath = strdup(texturesImgPath); }
    if (!node->imgPath) goto FAILED;
    /* Link it as the head of the list */
    obj->_textures_head = node;
    obj->_textures_head->name = strdup(name);
    if (!obj->_textures_head->name) goto FAILED;

    /* Bind the function pointers to our implementations */
    obj->setPosX         = impl_mykGameObjectSetPosX;
    obj->setPosY         = impl_mykGameObjectSetPosY;
    obj->setPosZ         = impl_mykGameObjectSetPosZ;
    obj->getPosX         = impl_mykGameObjectGetPosX;
    obj->getPosY         = impl_mykGameObjectGetPosY;
    obj->getPosZ         = impl_mykGameObjectGetPosZ;
    obj->getName         = impl_mykGameObjectGetName;
    obj->getTexturesHead = impl_mykGameObjectGetTexturesHead;
    obj->setTexture      = impl_mykGameObjectSetTexture;
    obj->addTexture      = impl_mykGameObjectAddTexture;

    return obj;

    FAILED:
    if (node) {
        free(node->imgPath);
        free(node->name);
        free(node);
    }
    if (obj) {
        free(obj->_name);
        free(obj);
    }

    return NULL;
}
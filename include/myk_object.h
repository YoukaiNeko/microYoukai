#ifndef MYK_OBJECT_H_
#define MYK_OBJECT_H_

#define MYK_DEFAULT_TEXTURE_PATH "DEFAULT"
#define SELF MykGameObject* self

typedef struct MykGameObject MykGameObject;
typedef struct myk_game_textures myk_game_textures;
typedef struct myk_game_objects myk_game_objects;

struct myk_game_textures {
    struct myk_game_textures* prev;
    struct myk_game_textures* next;
    char* imgPath;
    char* name;
};

struct MykGameObject {
    void* _parent;
    char* _name;
    double _posX; double _posY; double _posZ;
    myk_game_textures* _textures_head;
    void (*setPosX)(SELF, double newX);
    void (*setPosY)(SELF, double newY);
    void (*setPosZ)(SELF, double newZ);
    double (*getPosX)(SELF);
    double (*getPosY)(SELF);
    double (*getPosZ)(SELF);
    char* (*getName)(SELF);
    myk_game_textures* (*getTexturesHead)(SELF);

    int (*setTexture)(SELF, int index);
    int (*addTexture)(SELF, myk_game_textures* newTexture);
};

struct myk_game_objects {
    MykGameObject* prev;
    MykGameObject* next;
    MykGameObject* self;
};

extern myk_game_objects GLOBAL_MKYGAMEOBJ_HEAD; 
MykGameObject* newMykGameObject(const char* name, const char* texturesImgPath);

#endif

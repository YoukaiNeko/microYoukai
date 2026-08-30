#ifndef MYK_OBJECT_H_
#define MYK_OBJECT_H_

#define MYK_DEFAULT_TEXTURE_PATH "DEFAULT"


typedef struct MykGameObject MykGameObject;
typedef struct myk_game_textures myk_game_textures;
typedef struct myk_game_objects myk_game_objects;

struct myk_game_textures {
    myk_game_textures* prev;
    myk_game_textures* next;
    int split;
    int index;
    unsigned char visible;
    char* imgPath;
    char* name;
};

#define SELF MykGameObject* self
struct MykGameObject {
    void* _parent;
    void* _child;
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
#undef SELF

struct myk_game_objects {
    myk_game_objects* prev;
    myk_game_objects* next;
    MykGameObject* data;
};

extern myk_game_objects* GLOBAL_P_MYKGAMEOBJ_HEAD;
extern myk_game_objects* GLOBAL_P_MKYGAMEOBJ_TAIL;

MykGameObject* newMykGameObject(const char* name, const char* texturesImgPath);
void           delMykGameObject(MykGameObject* mykGameObject);

void FREE_GLOBAL_MYKGAMEOBJ_LINKEDLIST();
#endif

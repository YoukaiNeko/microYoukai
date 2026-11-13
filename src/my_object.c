/* ===========================================================================
 * src/my_object.c - my_object 纯类型系统实现
 *
 * 只实现对象图、引用计数、名字和 private_data。
 * 不包含渲染、事件、玩法或平台逻辑。
 * =========================================================================== */
#include "core/my_object.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MY_OBJ_F_DEAD 0x0001u

static char* my_strdup(const char* s) {
    size_t len;
    char* copy;

    if (s == NULL) {
        return NULL;
    }
    len = strlen(s) + 1u;
    copy = (char*)malloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

static my_object* my_object_from_sibling(const my_list_head* node) {
    return MY_CONTAINER_OF((my_list_head*)(void*)node, my_object, sibling);
}

static void my_list_add_tail(my_list_head* node, my_list_head* head) {
    node->prev       = head->prev;
    node->next       = head;
    head->prev->next = node;
    head->prev       = node;
}

static void my_list_del(my_list_head* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->next = node;
    node->prev = node;
}

static int my_object_is_ancestor(const my_object* ancestor, const my_object* node) {
    const my_object* walk;

    for (walk = node; walk != NULL; walk = walk->parent) {
        if (walk == ancestor) {
            return 1;
        }
    }
    return 0;
}

static void my_object_release(my_object* self) {
    if (self->type != NULL && self->type->release != NULL) {
        self->type->release(self);
        return;
    }
    my_object_free(self);
}

int my_object_valid(const my_object* self) {
    return self != NULL && self->magic == MY_OBJECT_MAGIC;
}

const char* my_object_type_name(const my_object* self) {
    if (!my_object_valid(self) || self->type == NULL) {
        return "";
    }
    return self->type->type_name != NULL ? self->type->type_name : "";
}

int my_object_init(my_object* self, const my_object_type* type, const char* name) {
    char* copy;

    if (self == NULL) {
        return MY_EINVAL;
    }
    copy = my_strdup(name);
    if (name != NULL && copy == NULL) {
        return MY_ENOMEM;
    }

    self->magic        = MY_OBJECT_MAGIC;
    self->ref.count    = 1;
    self->type         = type;
    self->name         = copy;
    self->parent       = NULL;
    self->private_data = NULL;
    self->flags        = 0;

    my_list_init(&self->children);
    my_list_init(&self->sibling);
    my_list_init(&self->listeners);
    return MY_OK;
}

my_object* my_object_new(const my_object_type* type, const char* name) {
    my_object* self = (my_object*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_object_init(self, type, name) != MY_OK) {
        free(self);
        return NULL;
    }
    return self;
}

void my_object_get(my_object* self) {
    if (my_object_valid(self)) {
        self->ref.count++;
    }
}

void my_object_put(my_object* self) {
    if (!my_object_valid(self)) {
        return;
    }
    if (self->ref.count <= 0) {
        fprintf(stderr, "[my_object] put() on zero refcount: %s\n",
                self->name != NULL ? self->name : "(null)");
        return;
    }
    if (--self->ref.count > 0) {
        return;
    }

    if (!my_list_empty(&self->children)) {
        fprintf(stderr, "[my_object] put() on object with children: %s\n",
                self->name != NULL ? self->name : "(null)");
        while (!my_list_empty(&self->children)) {
            my_object_destroy(my_object_from_sibling(self->children.next));
        }
    }
    if (self->parent != NULL) {
        fprintf(stderr, "[my_object] put() on attached object: %s\n",
                self->name != NULL ? self->name : "(null)");
        my_list_del(&self->sibling);
        self->parent = NULL;
    }
    my_object_release(self);
}

void my_object_free(my_object* self) {
    if (self == NULL) {
        return;
    }
    free(self->name);
    self->name  = NULL;
    self->magic = 0;
    free(self);
}

void my_object_destroy(my_object* self) {
    if (!my_object_valid(self)) {
        return;
    }
    while (!my_list_empty(&self->children)) {
        my_object* child = my_object_from_sibling(self->children.next);
        my_object_destroy(child);
    }
    if (self->parent != NULL) {
        (void)my_object_del_child(self);
        return;
    }
    my_object_put(self);
}

int my_object_add_child(my_object* parent, my_object* child) {
    if (!my_object_valid(parent) || !my_object_valid(child)) {
        return MY_EINVAL;
    }
    if (parent == child) {
        return MY_EINVAL;
    }
    if (child->parent != NULL) {
        return MY_EBUSY;
    }
    if (my_object_is_ancestor(child, parent)) {
        return MY_EINVAL;
    }

    my_list_add_tail(&child->sibling, &parent->children);
    child->parent = parent;
    return MY_OK;
}

int my_object_del_child(my_object* child) {
    if (!my_object_valid(child)) {
        return MY_EINVAL;
    }
    if (child->parent == NULL) {
        return MY_EINVAL;
    }
    my_list_del(&child->sibling);
    child->parent = NULL;
    my_object_put(child);
    return MY_OK;
}

my_object* my_object_first_child(const my_object* self) {
    if (!my_object_valid(self) || my_list_empty(&self->children)) {
        return NULL;
    }
    return my_object_from_sibling(self->children.next);
}

my_object* my_object_next_sibling(const my_object* self) {
    if (!my_object_valid(self) || self->parent == NULL) {
        return NULL;
    }
    if (self->sibling.next == &self->parent->children) {
        return NULL;
    }
    return my_object_from_sibling(self->sibling.next);
}

int my_object_child_count(const my_object* self) {
    const my_list_head* node;
    int count = 0;

    if (!my_object_valid(self)) {
        return 0;
    }
    for (node = self->children.next; node != &self->children; node = node->next) {
        count++;
    }
    return count;
}

int my_object_set_name(my_object* self, const char* name) {
    char* copy;

    if (!my_object_valid(self)) {
        return MY_EINVAL;
    }
    copy = my_strdup(name);
    if (name != NULL && copy == NULL) {
        return MY_ENOMEM;
    }
    free(self->name);
    self->name = copy;
    return MY_OK;
}

const char* my_object_name(const my_object* self) {
    return my_object_valid(self) ? self->name : NULL;
}

my_object* my_object_parent(const my_object* self) {
    return my_object_valid(self) ? self->parent : NULL;
}

int my_object_set_private(my_object* self, void* data) {
    if (!my_object_valid(self)) {
        return MY_EINVAL;
    }
    self->private_data = data;
    return MY_OK;
}

void* my_object_private(const my_object* self) {
    return my_object_valid(self) ? self->private_data : NULL;
}

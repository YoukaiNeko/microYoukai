/* ===========================================================================
 * src/my_input.c - 输入映射实现
 * =========================================================================== */
#include "core/my_input.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum my_bind_kind {
    MY_BIND_KEY = 1,
    MY_BIND_MOUSE,
    MY_BIND_AXIS,           /* 一对键模拟轴 */
    MY_BIND_GAMEPAD_BUTTON,
    MY_BIND_GAMEPAD_AXIS
};

typedef struct my_action {
    char name[32];
    int used;
    int down;
    int pressed;
    int released;
} my_action;

typedef struct my_binding {
    int action;
    int kind;
    int code;           /* KEY: keycode / MOUSE: button / GAMEPAD: button|axis */
    int negative;       /* AXIS: 负方向键 */
    int positive;       /* AXIS: 正方向键 */
    int invert;         /* GAMEPAD_AXIS: 轴值取反 */
} my_binding;

struct my_input {
    my_action actions[MY_INPUT_MAX_ACTIONS];
    int action_count;

    my_binding bindings[MY_INPUT_MAX_BINDINGS];
    int binding_count;

    int keys[32];
    int key_count;
    unsigned char mouse[8];

    unsigned char gamepad_buttons[MY_INPUT_MAX_GAMEPAD_BUTTONS];
    double gamepad_axes[MY_INPUT_MAX_GAMEPAD_AXES];
    double deadzone;
};

static int find_action(const my_input* self, const char* name) {
    int i;

    if (name == NULL) {
        return -1;
    }
    for (i = 0; i < self->action_count; i++) {
        if (self->actions[i].used && strcmp(self->actions[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static int add_action(my_input* self, const char* name) {
    my_action* action;

    if (self->action_count >= MY_INPUT_MAX_ACTIONS || name == NULL) {
        return -1;
    }
    action = &self->actions[self->action_count];
    memset(action, 0, sizeof(*action));
    strncpy(action->name, name, sizeof(action->name) - 1u);
    action->used = 1;
    return self->action_count++;
}

static int ensure_action(my_input* self, const char* name) {
    int id = find_action(self, name);

    if (id >= 0) {
        return id;
    }
    return add_action(self, name);
}

static int add_binding(my_input* self, int action, int kind, int code,
                       int negative, int positive, int invert) {
    my_binding* binding;

    if (self->binding_count >= MY_INPUT_MAX_BINDINGS) {
        return MY_ENOMEM;
    }
    binding = &self->bindings[self->binding_count++];
    binding->action = action;
    binding->kind = kind;
    binding->code = code;
    binding->negative = negative;
    binding->positive = positive;
    binding->invert = invert;
    return MY_OK;
}

static int key_held(const my_input* self, int key) {
    int i;

    for (i = 0; i < self->key_count; i++) {
        if (self->keys[i] == key) {
            return 1;
        }
    }
    return 0;
}

static void key_press(my_input* self, int key) {
    if (key_held(self, key) || self->key_count >= (int)(sizeof(self->keys) / sizeof(self->keys[0]))) {
        return;
    }
    self->keys[self->key_count++] = key;
}

static void key_release(my_input* self, int key) {
    int i;

    for (i = 0; i < self->key_count; i++) {
        if (self->keys[i] == key) {
            self->keys[i] = self->keys[self->key_count - 1];
            self->key_count--;
            return;
        }
    }
}

static double apply_deadzone(double value, double deadzone) {
    double magnitude;

    if (deadzone < 0.0) {
        deadzone = 0.0;
    }
    if (deadzone >= 1.0) {
        return 0.0;
    }
    if (fabs(value) <= deadzone) {
        return 0.0;
    }
    magnitude = (fabs(value) - deadzone) / (1.0 - deadzone);
    if (magnitude > 1.0) {
        magnitude = 1.0;
    }
    return value < 0.0 ? -magnitude : magnitude;
}

static int binding_down(const my_input* self, const my_binding* binding) {
    switch (binding->kind) {
    case MY_BIND_KEY:
        return key_held(self, binding->code);
    case MY_BIND_MOUSE:
        return binding->code >= 0 && binding->code < 8 &&
               self->mouse[binding->code] != 0;
    case MY_BIND_AXIS:
        return key_held(self, binding->negative) || key_held(self, binding->positive);
    case MY_BIND_GAMEPAD_BUTTON:
        return binding->code >= 0 &&
               binding->code < MY_INPUT_MAX_GAMEPAD_BUTTONS &&
               self->gamepad_buttons[binding->code] != 0;
    case MY_BIND_GAMEPAD_AXIS:
        return binding->code >= 0 &&
               binding->code < MY_INPUT_MAX_GAMEPAD_AXES &&
               fabs(self->gamepad_axes[binding->code]) > self->deadzone;
    default:
        return 0;
    }
}

static void recompute(my_input* self) {
    int i;
    int j;

    for (i = 0; i < self->action_count; i++) {
        my_action* action = &self->actions[i];
        int down = 0;
        int was_down;

        for (j = 0; j < self->binding_count; j++) {
            if (self->bindings[j].action == i && binding_down(self, &self->bindings[j])) {
                down = 1;
                break;
            }
        }
        was_down = action->down;
        action->down = down;
        if (!was_down && down) {
            action->pressed = 1;
        }
        if (was_down && !down) {
            action->released = 1;
        }
    }
}

/* 通知链回调的唯一入口，属于实现细节，不导出给使用者 */
static void my_input_handle_event(my_input* self, const my_event* ev) {
    int changed = 0;

    if (self == NULL || ev == NULL) {
        return;
    }

    switch (ev->type) {
    case MY_EV_KEY_DOWN:
        if (!key_held(self, ev->key)) {
            key_press(self, ev->key);
            changed = 1;
        }
        break;

    case MY_EV_KEY_UP:
        key_release(self, ev->key);
        changed = 1;
        break;

    case MY_EV_MOUSE_DOWN:
        if (ev->button >= 0 && ev->button < 8) {
            self->mouse[ev->button] = 1;
            changed = 1;
        }
        break;

    case MY_EV_MOUSE_UP:
        if (ev->button >= 0 && ev->button < 8) {
            self->mouse[ev->button] = 0;
            changed = 1;
        }
        break;

    case MY_EV_GAMEPAD_BUTTON_DOWN:
    case MY_EV_GAMEPAD_BUTTON_UP:
        if (ev->gamepad_button >= 0 &&
            ev->gamepad_button < MY_INPUT_MAX_GAMEPAD_BUTTONS) {
            self->gamepad_buttons[ev->gamepad_button] =
                (ev->type == MY_EV_GAMEPAD_BUTTON_DOWN) ? 1u : 0u;
            changed = 1;
        }
        break;

    case MY_EV_GAMEPAD_AXIS:
        if (ev->gamepad_axis >= 0 &&
            ev->gamepad_axis < MY_INPUT_MAX_GAMEPAD_AXES) {
            double value = ev->gamepad_value;

            if (value < -1.0) {
                value = -1.0;
            }
            if (value > 1.0) {
                value = 1.0;
            }
            self->gamepad_axes[ev->gamepad_axis] = value;
            changed = 1;
        }
        break;

    case MY_EV_GAMEPAD_REMOVED:
        /* 手柄拔掉时宁可多清一次，也不要把按键状态留在按下 */
        memset(self->gamepad_buttons, 0, sizeof(self->gamepad_buttons));
        memset(self->gamepad_axes, 0, sizeof(self->gamepad_axes));
        changed = 1;
        break;

    case MY_EV_FOCUS_OUT:
    case MY_EV_WINDOW_LEAVE:
        /* 失焦时清空，避免按键卡住 */
        self->key_count = 0;
        memset(self->mouse, 0, sizeof(self->mouse));
        memset(self->gamepad_buttons, 0, sizeof(self->gamepad_buttons));
        memset(self->gamepad_axes, 0, sizeof(self->gamepad_axes));
        changed = 1;
        break;

    default:
        break;
    }

    if (changed) {
        recompute(self);
    }
}

static int input_notifier(my_notifier* self, my_event* ev) {
    my_input_handle_event((my_input*)self->data, ev);
    return MY_EV_CONTINUE;
}

my_notifier* my_input_attach(my_input* self, my_ui_dispatcher* dispatcher) {
    if (self == NULL || dispatcher == NULL) {
        return NULL;
    }
    return my_ui_dispatcher_notifier_add(dispatcher, 100, input_notifier, self);
}

void my_input_detach(my_notifier* node) {
    my_dispatcher_notifier_del(node);
}

my_input* my_input_new(void) {
    my_input* self = (my_input*)calloc(1, sizeof(my_input));

    if (self != NULL) {
        self->deadzone = 0.2;
    }
    return self;
}

void my_input_free(my_input* self) {
    free(self);
}

int my_input_bind_key(my_input* self, const char* action, int key) {
    int id;

    if (self == NULL || action == NULL) {
        return MY_EINVAL;
    }
    id = ensure_action(self, action);
    if (id < 0) {
        return MY_ENOMEM;
    }
    return add_binding(self, id, MY_BIND_KEY, key, 0, 0, 0);
}

int my_input_bind_key_pair(my_input* self, const char* action, int negative, int positive) {
    int id;

    if (self == NULL || action == NULL) {
        return MY_EINVAL;
    }
    id = ensure_action(self, action);
    if (id < 0) {
        return MY_ENOMEM;
    }
    return add_binding(self, id, MY_BIND_AXIS, 0, negative, positive, 0);
}

int my_input_bind_mouse(my_input* self, const char* action, int button) {
    int id;

    if (self == NULL || action == NULL) {
        return MY_EINVAL;
    }
    id = ensure_action(self, action);
    if (id < 0) {
        return MY_ENOMEM;
    }
    return add_binding(self, id, MY_BIND_MOUSE, button, 0, 0, 0);
}

int my_input_bind_gamepad_button(my_input* self, const char* action, int button) {
    int id;

    if (self == NULL || action == NULL) {
        return MY_EINVAL;
    }
    id = ensure_action(self, action);
    if (id < 0) {
        return MY_ENOMEM;
    }
    return add_binding(self, id, MY_BIND_GAMEPAD_BUTTON, button, 0, 0, 0);
}

int my_input_bind_gamepad_axis(my_input* self, const char* action, int axis,
                               int invert) {
    int id;

    if (self == NULL || action == NULL) {
        return MY_EINVAL;
    }
    id = ensure_action(self, action);
    if (id < 0) {
        return MY_ENOMEM;
    }
    return add_binding(self, id, MY_BIND_GAMEPAD_AXIS, axis, 0, 0, invert);
}

void my_input_set_deadzone(my_input* self, double deadzone) {
    if (self == NULL) {
        return;
    }
    if (deadzone < 0.0) {
        deadzone = 0.0;
    }
    if (deadzone > 0.9) {
        deadzone = 0.9;
    }
    self->deadzone = deadzone;
    recompute(self);
}

double my_input_deadzone(const my_input* self) {
    return self != NULL ? self->deadzone : 0.0;
}

void my_input_begin_frame(my_input* self) {
    int i;

    if (self == NULL) {
        return;
    }
    for (i = 0; i < self->action_count; i++) {
        self->actions[i].pressed = 0;
        self->actions[i].released = 0;
    }
}

int my_input_down(const my_input* self, const char* action) {
    int id;

    if (self == NULL) {
        return 0;
    }
    id = find_action(self, action);
    return id >= 0 ? self->actions[id].down : 0;
}

int my_input_pressed(const my_input* self, const char* action) {
    int id;

    if (self == NULL) {
        return 0;
    }
    id = find_action(self, action);
    return id >= 0 ? self->actions[id].pressed : 0;
}

int my_input_released(const my_input* self, const char* action) {
    int id;

    if (self == NULL) {
        return 0;
    }
    id = find_action(self, action);
    return id >= 0 ? self->actions[id].released : 0;
}

double my_input_axis(const my_input* self, const char* action) {
    int id;
    int i;
    double value = 0.0;

    if (self == NULL) {
        return 0.0;
    }
    id = find_action(self, action);
    if (id < 0) {
        return 0.0;
    }
    for (i = 0; i < self->binding_count; i++) {
        const my_binding* binding = &self->bindings[i];

        if (binding->action != id) {
            continue;
        }
        if (binding->kind == MY_BIND_AXIS) {
            if (key_held(self, binding->positive)) {
                value += 1.0;
            }
            if (key_held(self, binding->negative)) {
                value -= 1.0;
            }
        } else if (binding->kind == MY_BIND_GAMEPAD_AXIS &&
                   binding->code >= 0 &&
                   binding->code < MY_INPUT_MAX_GAMEPAD_AXES) {
            double axis = apply_deadzone(self->gamepad_axes[binding->code],
                                         self->deadzone);

            value += binding->invert ? -axis : axis;
        }
    }
    if (value < -1.0) {
        value = -1.0;
    }
    if (value > 1.0) {
        value = 1.0;
    }
    return value;
}

int my_input_action_count(const my_input* self) {
    return self != NULL ? self->action_count : 0;
}

const char* my_input_action_name(const my_input* self, int id) {
    if (self == NULL || id < 0 || id >= self->action_count) {
        return NULL;
    }
    return self->actions[id].name;
}

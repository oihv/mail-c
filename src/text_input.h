#ifndef TEXT_INPUT_H
#define TEXT_INPUT_H

#include "base/base.h"
#include "third_party/raylib/src/raylib.h"

#define STB_TEXTEDIT_CHARTYPE u8
#define STB_TEXTEDIT_POSITIONTYPE int
#define STB_TEXTEDIT_UNDOSTATECOUNT 256
#define STB_TEXTEDIT_UNDOCHARCOUNT 256
#include "third_party/stb_textedit.h"

#define TEXT_INPUT_CAPACITY 512

typedef struct {
    // Always NUL-terminated; at most TEXT_INPUT_CAPACITY - 1 characters.
    char buffer[TEXT_INPUT_CAPACITY];
    int size;

    STB_TexteditState edit;

    Font font;
    float font_size;
    float padding;

    bool focused;
    bool selecting;

    // Horizontal scroll offset, updated by text_input_draw().
    float scroll_x;
} TextInput;

fn void text_input_init(TextInput *input, Font font, float font_size,
                        float padding);
fn void text_input_set_text(TextInput *input, const char *text);
fn const char *text_input_get_text(TextInput *input);

fn void text_input_update(TextInput *input, Rectangle bounds);
fn void text_input_draw(TextInput *input, Rectangle bounds);

#endif // TEXT_INPUT_H

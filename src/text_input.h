#ifndef TEXT_INPUT_H
#define TEXT_INPUT_H

#include "base/base.h"
#include "third_party/raylib/src/raylib.h"

#define STB_TEXTEDIT_CHARTYPE u8
#define STB_TEXTEDIT_POSITIONTYPE int
#define STB_TEXTEDIT_UNDOSTATECOUNT 256
#define STB_TEXTEDIT_UNDOCHARCOUNT 256
#include "third_party/stb_textedit.h"

#define TEXT_INPUT_CAPACITY 8192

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
    bool multiline;
    bool mask; // render every character as '*' (password fields)

    // Scroll offsets, updated by text_input_draw().
    float scroll_x;
    float scroll_y;
} TextInput;

fn void text_input_init(TextInput *input, Font font, float font_size,
                        float padding);
// Switches the field between single-line and multi-line mode. Multi-line mode
// keeps '\n' in the buffer and lays the text out on multiple rows.
fn void text_input_set_multiline(TextInput *input, bool multiline);
// Enables or disables password masking. Masking only affects display; the
// buffer always contains the real text.
fn void text_input_set_mask(TextInput *input, bool mask);
fn void text_input_set_text(TextInput *input, const char *text);
fn const char *text_input_get_text(TextInput *input);

fn void text_input_update(TextInput *input, Rectangle bounds);
fn void text_input_draw(TextInput *input, Rectangle bounds);

#endif // TEXT_INPUT_H

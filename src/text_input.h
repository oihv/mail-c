#ifndef TEXT_INPUT_H
#define TEXT_INPUT_H

#define STB_TEXTEDIT_CHARTYPE u8
#define STB_TEXTEDIT_POSITIONTYPE u64
#define STB_TEXTEDIT_UNDOSTATECOUNT 256
#define STB_TEXTEDIT_UNDOCHARCOUNT 256
#include "third_party/stb_textedit.h"

#define TEXT_INPUT_CAPACITY 512

typedef struct {
    char buffer[TEXT_INPUT_CAPACITY];
    int size;

    STB_TexteditState edit;

    Font font;
    float font_size;
    float padding;

    bool focused;
    bool selecting;
} TextInput;

fn void text_input_update(TextInput *input, Rectangle bounds);
fn void text_input_draw(TextInput *input, Rectangle bounds);

#endif // TEXT_INPUT_H

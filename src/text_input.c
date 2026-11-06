// stb_textedit defines
#define STB_TEXTEDIT_STRING TextInput
#define STB_TEXTEDIT_STRINGLEN(obj) ((obj)->size)
#define STB_TEXTEDIT_GETCHAR(obj, i) ((obj)->buffer[i])
#define STB_TEXTEDIT_NEWLINE '\n'
#define STB_TEXTEDIT_DELETECHARS(obj, i, n) text_input_delete(obj, i, n)

#define STB_TEXTEDIT_INSERTCHARS(obj, i, c, n) text_input_insert(obj, i, c, n)

#define STB_TEXTEDIT_GETWIDTH(obj, n, i)                                       \
  text_input_width(obj, (obj)->buffer[(n) + (i)])

#define STB_TEXTEDIT_KEYTOTEXT(k) ((k) >= 32 && (k) <= 126 ? (k) : -1)

#define STB_TEXTEDIT_IS_SPACE(ch) \
  char_is_space(ch)

#define STB_TEXTEDIT_LAYOUTROW(r, obj, n) text_input_layout(r, obj, n)

// Internal key codes. All are outside Unicode's range.
#define STB_TEXTEDIT_K_SHIFT       0x40000000
#define STB_TEXTEDIT_K_LEFT        0x01000001
#define STB_TEXTEDIT_K_RIGHT       0x01000002
#define STB_TEXTEDIT_K_UP           0x01000003
#define STB_TEXTEDIT_K_DOWN         0x01000004
#define STB_TEXTEDIT_K_LINESTART    0x01000005
#define STB_TEXTEDIT_K_LINEEND      0x01000006
#define STB_TEXTEDIT_K_TEXTSTART    0x01000007
#define STB_TEXTEDIT_K_TEXTEND      0x01000008
#define STB_TEXTEDIT_K_DELETE       0x01000009
#define STB_TEXTEDIT_K_BACKSPACE    0x0100000A
#define STB_TEXTEDIT_K_UNDO         0x0100000B
#define STB_TEXTEDIT_K_REDO         0x0100000C
#define STB_TEXTEDIT_K_WORDLEFT     0x0100000D
#define STB_TEXTEDIT_K_WORDRIGHT    0x0100000E
#define STB_TEXTEDIT_K_INSERT       0x0100000F
#define STB_TEXTEDIT_K_PGUP         0x01000010
#define STB_TEXTEDIT_K_PGDOWN       0x01000011

// forward declarations for the callbacks stb_textedit uses
fn void text_input_delete(TextInput *input, u64 pos, u64 count);
fn i32 text_input_insert(TextInput *input, u64 pos, const u8 *chars, u64 count);
fn float text_input_width(TextInput *input, u8 c);
fn void text_input_layout(StbTexteditRow *row, TextInput *input, u64 start);

#define STB_TEXTEDIT_IMPLEMENTATION
#include "third_party/stb_textedit.h"

// internal definitions
// # string operations
fn void text_input_delete(TextInput* input, u64 pos, u64 count) {
  if (pos < 0 || count <= 0 || pos >= input->size)
    return;

  if (count > input->size - pos)
    count = input->size - pos;

  memmove(input->buffer + pos, input->buffer + pos + count,
          input->size - pos - count);

  input->size -= count;
}

fn i32 text_input_insert(TextInput* input, u64 pos, const u8* chars,
                         u64 count) {
  if (pos < 0 || pos > input->size || count <= 0)
    return 0;

  if (pos + count > TEXT_INPUT_CAPACITY)
    return 0;

  memmove(input->buffer + pos + count, input->buffer + pos,
          input->size - pos + 1);

  memcpy(input->buffer + pos, chars, count);
  input->size += count;

  return 1;
}

// # layout functions
fn float text_input_width(TextInput* input, u8 c) {
  u8 str[] = {c, '\0'};

  return MeasureTextEx(input->font, (char*)str, input->font_size, 0).x;
}

fn void text_input_layout(StbTexteditRow* row, TextInput* input, u64 start) {
  row->x0 = 0;
  row->x1 = 0;
  row->ymin = 0;
  row->ymax = input->font_size;
  row->baseline_y_delta = input->font_size;
  row->num_chars = input->size - start;

  for (int i = 0; i < row->num_chars; ++i) {
    row->x1 += text_input_width(input, input->buffer[start + i]);
  }
}

// external definitions
fn void text_input_update(TextInput *input, Rectangle bounds)
{
    Vector2 mouse = GetMousePosition();

    // Mouse focus and cursor positioning.
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(mouse, bounds)) {
            input->focused = true;
            input->selecting = true;

            stb_textedit_click(
                input,
                &input->edit,
                mouse.x - bounds.x - input->padding,
                mouse.y - bounds.y
            );
        } else {
            input->focused = false;
            input->selecting = false;
        }
    }

    // Mouse selection.
    if (input->selecting &&
        IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {

        stb_textedit_drag(
            input,
            &input->edit,
            mouse.x - bounds.x - input->padding,
            mouse.y - bounds.y
        );
    }

    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        input->selecting = false;

    if (!input->focused)
        return;

    bool shift =
        IsKeyDown(KEY_LEFT_SHIFT) ||
        IsKeyDown(KEY_RIGHT_SHIFT);

    bool ctrl =
        IsKeyDown(KEY_LEFT_CONTROL) ||
        IsKeyDown(KEY_RIGHT_CONTROL);

    // Shortcuts.
    if (ctrl && IsKeyPressed(KEY_A)) {
        input->edit.select_start = 0;
        input->edit.select_end = input->size;
        input->edit.cursor = input->size;
    }

    if (ctrl && IsKeyPressed(KEY_C)) {
        int start = input->edit.select_start;
        int end = input->edit.select_end;

        if (start > end) {
            int tmp = start;
            start = end;
            end = tmp;
        }

        if (start < end) {
            char selected[TEXT_INPUT_CAPACITY];

            memcpy(
                selected,
                input->buffer + start,
                end - start
            );

            selected[end - start] = '\0';
            SetClipboardText(selected);
        }
    }

    if (ctrl && IsKeyPressed(KEY_V)) {
        const char *clipboard = GetClipboardText();

        if (clipboard) {
            u8 filtered[TEXT_INPUT_CAPACITY];
            int count = 0;

            for (int i = 0;
                 clipboard[i] &&
                 count < TEXT_INPUT_CAPACITY - 1;
                 ++i) {

                if (clipboard[i] >= 32 &&
                    clipboard[i] <= 126) {
                    filtered[count++] = clipboard[i];
                }
            }

            if (count > 0) {
                stb_textedit_paste(
                    input,
                    &input->edit,
                    filtered,
                    count
                );
            }
        }
    }

    // Navigation.
    if (IsKeyPressed(KEY_LEFT))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_LEFT |
            (shift ? STB_TEXTEDIT_K_SHIFT : 0));

    if (IsKeyPressed(KEY_RIGHT))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_RIGHT |
            (shift ? STB_TEXTEDIT_K_SHIFT : 0));

    if (IsKeyPressed(KEY_HOME))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_LINESTART);

    if (IsKeyPressed(KEY_END))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_LINEEND);

    // Deletion.
    if (IsKeyPressed(KEY_BACKSPACE))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_BACKSPACE);

    if (IsKeyPressed(KEY_DELETE))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_DELETE);

    // Undo / redo.
    if (ctrl && IsKeyPressed(KEY_Z))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_UNDO);

    if (ctrl && IsKeyPressed(KEY_Y))
        stb_textedit_key(input, &input->edit,
            STB_TEXTEDIT_K_REDO);

    // Character input.
    int c;

    while ((c = GetCharPressed()) != 0) {
        if (c >= 32 && c <= 126)
            stb_textedit_key(input, &input->edit, c);
    }
}


fn void text_input_draw(TextInput *input, Rectangle bounds)
{
    Color bg = { 35, 35, 45, 255 };
    Color border = input->focused
        ? (Color){ 100, 140, 220, 255 }
        : (Color){ 70, 70, 80, 255 };

    DrawRectangleRec(bounds, bg);
    DrawRectangleLinesEx(bounds, 1, border);

    float x = bounds.x + input->padding;
    float y = bounds.y +
        (bounds.height - input->font_size) / 2;

    int start = input->edit.select_start;
    int end = input->edit.select_end;

    if (start > end) {
        int tmp = start;
        start = end;
        end = tmp;
    }

    for (int i = 0; i < input->size; ++i) {
        float width = text_input_width(
            input, input->buffer[i]
        );

        if (i >= start && i < end) {
            DrawRectangleRec(
                (Rectangle){ x, y, width, input->font_size },
                (Color){ 65, 105, 180, 150 }
            );
        }

        char str[] = { input->buffer[i], '\0' };

        DrawTextEx(
            input->font,
            str,
            (Vector2){ x, y },
            input->font_size,
            0,
            WHITE
        );

        x += width;
    }

    // Cursor.
    if (input->focused &&
        ((int)(GetTime() * 2) % 2 == 0)) {

        float cursor_x = bounds.x + input->padding;

        for (int i = 0; i < input->edit.cursor; ++i)
            cursor_x += text_input_width(
                input, input->buffer[i]
            );

        DrawRectangle(
            (int)cursor_x,
            (int)y,
            1,
            (int)input->font_size,
            WHITE
        );
    }
}

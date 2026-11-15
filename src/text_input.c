#include <string.h>

#include "base/base.h"
#include "third_party/raylib/src/raylib.h"
#include "text_input.h"

// stb_textedit defines
#define STB_TEXTEDIT_STRING TextInput
#define STB_TEXTEDIT_STRINGLEN(obj) ((obj)->size)
#define STB_TEXTEDIT_GETCHAR(obj, i) ((u8)(obj)->buffer[i])
#define STB_TEXTEDIT_NEWLINE '\n'
#define STB_TEXTEDIT_DELETECHARS(obj, i, n) text_input_delete(obj, i, n)
#define STB_TEXTEDIT_INSERTCHARS(obj, i, c, n) text_input_insert(obj, i, c, n)

#define STB_TEXTEDIT_GETWIDTH(obj, n, i)                                       \
  text_input_width(obj, (u8)(obj)->buffer[(n) + (i)])

#define STB_TEXTEDIT_KEYTOTEXT(k) (((k) >= 32 && (k) <= 126) ? (k) : -1)

#define STB_TEXTEDIT_IS_SPACE(ch) char_is_space((u8)(ch))

#define STB_TEXTEDIT_LAYOUTROW(r, obj, n) text_input_layout(r, obj, n)

// Internal key codes. All are outside Unicode's range.
#define STB_TEXTEDIT_K_SHIFT 0x40000000
#define STB_TEXTEDIT_K_LEFT 0x01000001
#define STB_TEXTEDIT_K_RIGHT 0x01000002
#define STB_TEXTEDIT_K_UP 0x01000003
#define STB_TEXTEDIT_K_DOWN 0x01000004
#define STB_TEXTEDIT_K_LINESTART 0x01000005
#define STB_TEXTEDIT_K_LINEEND 0x01000006
#define STB_TEXTEDIT_K_TEXTSTART 0x01000007
#define STB_TEXTEDIT_K_TEXTEND 0x01000008
#define STB_TEXTEDIT_K_DELETE 0x01000009
#define STB_TEXTEDIT_K_BACKSPACE 0x0100000A
#define STB_TEXTEDIT_K_UNDO 0x0100000B
#define STB_TEXTEDIT_K_REDO 0x0100000C
#define STB_TEXTEDIT_K_WORDLEFT 0x0100000D
#define STB_TEXTEDIT_K_WORDRIGHT 0x0100000E
#define STB_TEXTEDIT_K_INSERT 0x0100000F
#define STB_TEXTEDIT_K_PGUP 0x01000010
#define STB_TEXTEDIT_K_PGDOWN 0x01000011

// Forward declarations for the callbacks stb_textedit uses.
fn void text_input_delete(TextInput* input, int pos, int count);
fn i32 text_input_insert(TextInput* input, int pos, const u8* chars, int count);
fn float text_input_width(TextInput* input, u8 c);
fn void text_input_layout(StbTexteditRow* row, TextInput* input, int start);

#define STB_TEXTEDIT_IMPLEMENTATION
#include "third_party/stb_textedit.h"

// # helpers

fn bool text_input_key_pressed(int key) {
  return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

fn float text_input_text_top(TextInput* input, Rectangle bounds) {
  return bounds.y + (bounds.height - input->font_size) * 0.5f;
}

fn float text_input_text_x(TextInput* input, Rectangle bounds) {
  return bounds.x + input->padding - input->scroll_x;
}

fn void text_input_copy_selection(TextInput* input) {
  int start = input->edit.select_start;
  int end = input->edit.select_end;

  if (start > end) {
    int tmp = start;
    start = end;
    end = tmp;
  }

  if (start < 0)
    start = 0;
  if (end > input->size)
    end = input->size;
  if (start >= end)
    return;

  char selected[TEXT_INPUT_CAPACITY];
  memcpy(selected, input->buffer + start, (size_t)(end - start));
  selected[end - start] = '\0';
  SetClipboardText(selected);
}

// # string operations
fn void text_input_delete(TextInput* input, int pos, int count) {
  if (pos < 0 || count <= 0 || pos >= input->size)
    return;

  if (count > input->size - pos)
    count = input->size - pos;

  memmove(input->buffer + pos, input->buffer + pos + count,
          (size_t)(input->size - pos - count));

  input->size -= count;
  input->buffer[input->size] = '\0';
}

fn i32 text_input_insert(TextInput* input, int pos, const u8* chars,
                         int count) {
  if (pos < 0 || pos > input->size || count <= 0)
    return 0;

  // Reserve one byte for the terminating NUL.
  if (count > (TEXT_INPUT_CAPACITY - 1) - input->size)
    return 0;

  memmove(input->buffer + pos + count, input->buffer + pos,
          (size_t)(input->size - pos));
  memmove(input->buffer + pos, chars, (size_t)count);

  input->size += count;
  input->buffer[input->size] = '\0';

  return 1;
}

// # layout functions
fn float text_input_width(TextInput* input, u8 c) {
  char str[] = {(char)c, '\0'};

  return MeasureTextEx(input->font, str, input->font_size, 0).x;
}

fn void text_input_layout(StbTexteditRow* row, TextInput* input, int start) {
  row->x0 = 0;
  row->x1 = 0;
  row->ymin = 0;
  row->ymax = input->font_size;
  row->baseline_y_delta = input->font_size;
  row->num_chars = input->size - start;

  for (int i = 0; i < row->num_chars; ++i)
    row->x1 += text_input_width(input, (u8)input->buffer[start + i]);
}

// # public API
fn void text_input_init(TextInput* input, Font font, float font_size,
                        float padding) {
  memset(input, 0, sizeof(*input));

  input->font = font;
  input->font_size = font_size;
  input->padding = padding;

  stb_textedit_initialize_state(&input->edit, 1); // single-line
  input->edit.row_count_per_page = 1;
}

fn void text_input_set_text(TextInput* input, const char* text) {
  int length = text ? (int)strlen(text) : 0;

  if (length > TEXT_INPUT_CAPACITY - 1)
    length = TEXT_INPUT_CAPACITY - 1;

  if (length > 0)
    memcpy(input->buffer, text, (size_t)length);

  input->buffer[length] = '\0';
  input->size = length;

  stb_textedit_initialize_state(&input->edit, 1);
  input->edit.row_count_per_page = 1;
  input->scroll_x = 0;
}

fn const char* text_input_get_text(TextInput* input) { return input->buffer; }

fn void text_input_update(TextInput* input, Rectangle bounds) {
  Vector2 mouse = GetMousePosition();
  float text_x = text_input_text_x(input, bounds);
  float text_y = text_input_text_top(input, bounds);

  // Mouse focus and cursor positioning.
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(mouse, bounds)) {
      input->focused = true;
      input->selecting = true;

      stb_textedit_click(input, &input->edit, mouse.x - text_x,
                         mouse.y - text_y);
    } else {
      input->focused = false;
      input->selecting = false;
    }
  }

  // Mouse selection.
  if (input->selecting && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    stb_textedit_drag(input, &input->edit, mouse.x - text_x, mouse.y - text_y);
  }

  if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    input->selecting = false;

  if (!input->focused)
    return;

  bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
  int mod = shift ? STB_TEXTEDIT_K_SHIFT : 0;

  // Shortcuts.
  if (ctrl && IsKeyPressed(KEY_A)) {
    input->edit.select_start = 0;
    input->edit.select_end = input->size;
    input->edit.cursor = input->size;
    input->edit.has_preferred_x = 0;
  }

  if (ctrl && IsKeyPressed(KEY_C))
    text_input_copy_selection(input);

  if (ctrl && IsKeyPressed(KEY_X)) {
    text_input_copy_selection(input);
    stb_textedit_cut(input, &input->edit);
  }

  if (ctrl && IsKeyPressed(KEY_V)) {
    const char* clipboard = GetClipboardText();

    if (clipboard) {
      int selection_start = input->edit.select_start;
      int selection_end = input->edit.select_end;
      int selection_size = selection_start > selection_end
                               ? selection_start - selection_end
                               : selection_end - selection_start;

      int available =
          (TEXT_INPUT_CAPACITY - 1) - (input->size - selection_size);

      if (available > 0) {
        u8 filtered[TEXT_INPUT_CAPACITY];
        int count = 0;

        for (int i = 0; clipboard[i] && count < available; ++i) {
          u8 c = (u8)clipboard[i];

          if (c >= 32 && c <= 126)
            filtered[count++] = c;
        }

        if (count > 0)
          stb_textedit_paste(input, &input->edit, filtered, count);
      }
    }
  }

  // Undo / redo.
  if (ctrl && IsKeyPressed(KEY_Z)) {
    stb_textedit_key(input, &input->edit,
                     shift ? STB_TEXTEDIT_K_REDO : STB_TEXTEDIT_K_UNDO);
  }

  if (ctrl && IsKeyPressed(KEY_Y))
    stb_textedit_key(input, &input->edit, STB_TEXTEDIT_K_REDO);

  // Navigation.
  if (text_input_key_pressed(KEY_LEFT)) {
    int key = ctrl ? STB_TEXTEDIT_K_WORDLEFT : STB_TEXTEDIT_K_LEFT;
    stb_textedit_key(input, &input->edit, key | mod);
  }

  if (text_input_key_pressed(KEY_RIGHT)) {
    int key = ctrl ? STB_TEXTEDIT_K_WORDRIGHT : STB_TEXTEDIT_K_RIGHT;
    stb_textedit_key(input, &input->edit, key | mod);
  }

  if (text_input_key_pressed(KEY_UP))
    stb_textedit_key(input, &input->edit, STB_TEXTEDIT_K_UP | mod);

  if (text_input_key_pressed(KEY_DOWN))
    stb_textedit_key(input, &input->edit, STB_TEXTEDIT_K_DOWN | mod);

  if (text_input_key_pressed(KEY_HOME)) {
    int key = ctrl ? STB_TEXTEDIT_K_TEXTSTART : STB_TEXTEDIT_K_LINESTART;
    stb_textedit_key(input, &input->edit, key | mod);
  }

  if (text_input_key_pressed(KEY_END)) {
    int key = ctrl ? STB_TEXTEDIT_K_TEXTEND : STB_TEXTEDIT_K_LINEEND;
    stb_textedit_key(input, &input->edit, key | mod);
  }

  // Deletion.
  if (text_input_key_pressed(KEY_BACKSPACE))
    stb_textedit_key(input, &input->edit, STB_TEXTEDIT_K_BACKSPACE | mod);

  if (text_input_key_pressed(KEY_DELETE))
    stb_textedit_key(input, &input->edit, STB_TEXTEDIT_K_DELETE | mod);

  // Insert / overwrite mode.
  if (IsKeyPressed(KEY_INSERT))
    stb_textedit_key(input, &input->edit, STB_TEXTEDIT_K_INSERT);

  // Character input.
  int c;

  while ((c = GetCharPressed()) != 0) {
    if (c >= 32 && c <= 126)
      stb_textedit_key(input, &input->edit, c);
  }
}

fn void text_input_draw(TextInput* input, Rectangle bounds) {
  if (input->font_size <= 0.0f)
    return;

  Color bg = {35, 35, 45, 255};
  Color border =
      input->focused ? (Color){100, 140, 220, 255} : (Color){70, 70, 80, 255};

  DrawRectangleRec(bounds, bg);
  DrawRectangleLinesEx(bounds, 1, border);

  float text_y = text_input_text_top(input, bounds);
  float view_width = bounds.width - input->padding * 2.0f;

  if (view_width < 1.0f)
    view_width = 1.0f;

  // Measure every glyph once so the cursor and scroll position can be
  // computed before anything is drawn.
  float widths[TEXT_INPUT_CAPACITY];
  float total_width = 0.0f;
  float cursor_x = 0.0f;

  for (int i = 0; i < input->size; ++i) {
    widths[i] = text_input_width(input, (u8)input->buffer[i]);

    if (i == input->edit.cursor)
      cursor_x = total_width;

    total_width += widths[i];
  }

  if (input->edit.cursor >= input->size)
    cursor_x = total_width;

  // Keep the cursor inside the visible part of the field.
  float max_scroll = total_width - view_width;

  if (max_scroll < 0.0f)
    max_scroll = 0.0f;

  if (cursor_x - input->scroll_x > view_width)
    input->scroll_x = cursor_x - view_width;

  if (cursor_x < input->scroll_x)
    input->scroll_x = cursor_x;

  if (input->scroll_x > max_scroll)
    input->scroll_x = max_scroll;

  if (input->scroll_x < 0.0f)
    input->scroll_x = 0.0f;

  int start = input->edit.select_start;
  int end = input->edit.select_end;

  if (start > end) {
    int tmp = start;
    start = end;
    end = tmp;
  }

  if (start < 0)
    start = 0;
  if (end > input->size)
    end = input->size;

  int clip_x = (int)(bounds.x + input->padding);
  int clip_y = (int)bounds.y;
  int clip_width = (int)(bounds.width - input->padding * 2.0f);
  int clip_height = (int)bounds.height;

  bool clipped = clip_width > 0 && clip_height > 0;

  if (clipped)
    BeginScissorMode(clip_x, clip_y, clip_width, clip_height);

  float x = bounds.x + input->padding - input->scroll_x;

  for (int i = 0; i < input->size; ++i) {
    if (i >= start && i < end) {
      DrawRectangleRec((Rectangle){x, text_y, widths[i], input->font_size},
                       (Color){65, 105, 180, 150});
    }

    char str[] = {input->buffer[i], '\0'};

    DrawTextEx(input->font, str, (Vector2){x, text_y}, input->font_size, 0,
               WHITE);

    x += widths[i];
  }

  // Cursor.
  if (input->focused && ((int)(GetTime() * 2) % 2 == 0)) {
    float cursor_screen_x =
        bounds.x + input->padding - input->scroll_x + cursor_x;

    DrawRectangle((int)cursor_screen_x, (int)text_y, 1, (int)input->font_size,
                  WHITE);
  }

  if (clipped)
    EndScissorMode();
}

#ifndef GUI_H
#define GUI_H

#include "third_party/raylib/src/raylib.h"
#define CLAY_IMPLEMENTATION
#pragma push_macro("fn") // temporarily undefine
#undef fn
#include "third_party/clay/clay.h"
#include "third_party/clay/clay_renderer_raylib.h"
#pragma pop_macro("fn")

#include "text_input.h"
#include "text_input.c"

typedef enum { GUI_State_Login, GUI_State_Menu, GUI_State_Compose } GUI_State;

typedef struct Notif Notif;
struct Notif {
  Notif* next;
  String8 msg;
  f32 elapsed;
};

typedef struct NotifList NotifList;
struct NotifList {
  Notif* first;
  Notif* last;
  u64 node_count;
};

// Colors
const Clay_Color COLOR_LIGHT = (Clay_Color){224, 215, 210, 255};
const Clay_Color COLOR_RED = (Clay_Color){168, 66, 28, 255};
const Clay_Color COLOR_ORANGE = (Clay_Color){225, 138, 50, 255};

/*
  Base component color of "Polar Night".

  Used for texts, backgrounds, carets and structuring characters like curly- and
  square brackets.
  */
const Clay_Color COLOR_NORD0 = (Clay_Color){46, 52, 64, 255};

/*
  Lighter shade color of the base component color.

  Used as a lighter background color for UI elements like status bars.
  */
const Clay_Color COLOR_NORD1 = (Clay_Color){59, 66, 82, 255};

/*
  Lighter shade color of the base component color.

  Used as line highlighting in the editor.
  In the UI scope it may be used as selection- and highlight color.
  */
const Clay_Color COLOR_NORD2 = (Clay_Color){67, 76, 94, 255};

/*
  Lighter shade color of the base component color.

  Used for comments, invisibles, indent- and wrap guide marker.
  In the UI scope used as pseudoclass color for disabled elements.
  */
const Clay_Color COLOR_NORD3 = (Clay_Color){76, 86, 106, 255};

/*
  Base component color of "Snow Storm".

  Main color for text, variables, constants and attributes.
  In the UI scope used as semi-light background depending on the theme shading
  design.
  */
const Clay_Color COLOR_NORD4 = (Clay_Color){216, 222, 233, 255};

/*
  Lighter shade color of the base component color.

  Used as a lighter background color for UI elements like status bars.
  Used as semi-light background depending on the theme shading design.
  */
const Clay_Color COLOR_NORD5 = (Clay_Color){229, 233, 240, 255};

/*
  Lighter shade color of the base component color.

  Used for punctuations, carets and structuring characters like curly- and
  square brackets. In the UI scope used as background, selection- and highlight
  color depending on the theme shading design.
  */
const Clay_Color COLOR_NORD6 = (Clay_Color){236, 239, 244, 255};

/*
  Bluish core color.

  Used for classes, types and documentation tags.
  */
const Clay_Color COLOR_NORD7 = (Clay_Color){143, 188, 187, 255};

/*
  Bluish core accent color.

  Represents the accent color of the color palette.
  Main color for primary UI elements and methods/functions.

  Can be used for
    - Markup quotes
    - Markup link URLs
  */
const Clay_Color COLOR_NORD8 = (Clay_Color){136, 192, 208, 255};

/*
  Bluish core color.

  Used for language-specific syntactic/reserved support characters and keywords,
  operators, tags, units and punctuations like (semi)colons,commas and braces.
  */
const Clay_Color COLOR_NORD9 = (Clay_Color){129, 161, 193, 255};

/*
  Bluish core color.

  Used for markup doctypes, import/include/require statements, pre-processor
  statements and at-rules (`@`).
  */
const Clay_Color COLOR_NORD10 = (Clay_Color){94, 129, 172, 255};

/*
  Colorful component color.

  Used for errors, git/diff deletion and linter marker.
  */
const Clay_Color COLOR_NORD11 = (Clay_Color){191, 97, 106, 255};

/*
  Colorful component color.

  Used for annotations.
  */
const Clay_Color COLOR_NORD12 = (Clay_Color){208, 135, 112, 255};

/*
  Colorful component color.

  Used for escape characters, regular expressions and markup entities.
  In the UI scope used for warnings and git/diff renamings.
  */
const Clay_Color COLOR_NORD13 = (Clay_Color){235, 203, 139, 255};

/*
  Colorful component color.

  Main color for strings and attribute values.
  In the UI scope used for git/diff additions and success visualizations.
  */
const Clay_Color COLOR_NORD14 = (Clay_Color){163, 190, 140, 255};

/*
  Colorful component color.

  Used for numbers.
  */
const Clay_Color COLOR_NORD15 = (Clay_Color){180, 142, 173, 255};

fn void gui_login(Context* ctx);
fn void gui_menu(Context* ctx);
fn void gui_compose(Context* ctx);

fn void notif_push(Context* ctx, String8 msg);
fn void notif_update(Context* ctx, f32 dt);
fn void gui_notifications(Context* ctx);

#endif // GUI_H

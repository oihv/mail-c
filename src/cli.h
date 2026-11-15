#ifndef CLI_H
#define CLI_H

typedef enum {
  CLI_State_Login,
  CLI_State_Menu,
  CLI_State_Inbox,
  CLI_State_Compose,
  CLI_State_Refresh,
  CLI_State_Quit,
  CLI_State_COUNT
} CLI_State;

// forward declare from client.h
typedef struct Context Context;

// Large enough for the biggest single input line (the recipient list, which is
// MAX_RECIPIENT addresses of up to MAX_USERNAME_LENGTH bytes separated by ';').
#define CLI_INPUT_CAP 4096
#define MAX_USERNAME_LENGTH 256
#define MAX_PASS_LENGTH 256

fn String8 cli_read_line(Arena* arena);
fn void cli_login(Arena* arena, Context* ctx);
fn void cli_menu(Context* ctx);
fn void cli_inbox(Context* ctx);
fn void cli_compose(Context* ctx);

#endif

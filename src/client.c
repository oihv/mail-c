/*
** client.c -- a stream socket client demo
*/

#include "base/base.h"
#include "base64.h"
#include "config.h"
#include "db.h"
#include "network.h"
#include "smtp.h"
#include "pop3.h"
#include "imf.h"
#include "cli.h"
#include "gui/gui.h"
#include "async.h"
#include "client.h"
#include "threadpool.h"
#include "action.h"
#include "clay_util.h"

#include "base/base.c"
#include "base64.c"
#include "config.c"
#include "db.c"
#include "network.c"
#include "parse.c"
#include "smtp.c"
#include "pop3.c"
#include "imf.c"
#include "cli.c"
#include "gui/gui.c"
#include "async.c"
#include "action.c"

// Error handling helper
void HandleClayErrors(Clay_ErrorData errorData) {
  printf("%s", errorData.errorText.chars);
}

int main(int argc, char** argv) {
  Clay_Raylib_Initialize(1024, 768, "EggChat",
                         FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI |
                             FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);

  Arena* perm_arena = arena_alloc(MB(64), KB(64));
  log_active = log_alloc();
  log_scope_begin();

  uint64_t clayRequiredMemory = Clay_MinMemorySize();
  Clay_Arena clayMemory = Clay_CreateArenaWithCapacityAndMemory(
      clayRequiredMemory, malloc(clayRequiredMemory));
  Clay_Initialize(
      clayMemory,
      (Clay_Dimensions){.width = GetScreenWidth(), .height = GetScreenHeight()},
      (Clay_ErrorHandler){HandleClayErrors});
  Font font;
  font = LoadFontEx("asset/Roboto-Regular.ttf", 48, 0, 400);
  SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  Clay_SetMeasureTextFunction(Raylib_MeasureText, &font);

  Context ctx = {0};
  ctx.gui_state = GUI_State_Login;
  ctx.notif_arena = arena_alloc(MB(64), KB(64));

  // Enable debugger
  Clay_SetDebugModeEnabled(true);

  // async subsytem
  ctx.async = async_create();

  // text input initialization
  TextInput username_input;
  text_input_init(&username_input, font, 24.0f, 8.0f);
  TextInput password_input;
  text_input_init(&password_input, font, 24.0f, 8.0f);

  if (argc != 2) {
    fprintf(stderr, "Config file not provided\nusage: server <config file>\n");
    goto cleanup;
  }

  ctx.conf = config_from_file(perm_arena, str8_cstring(argv[1]));

  // initialization
  {
    // setup socket
    Net_Socket conn_result = net_connect(ctx.conf.addr, ctx.conf.pop3_port);
    if (conn_result.status != Net_Status_Ok) {
      goto cleanup;
    }
    ctx.pop3_fd = conn_result.fd;

    // connect tls
    Net_SSL ssl_result = tls_connect(ctx.pop3_fd);
    if (ssl_result.ok == false) {
      goto cleanup;
    }
    ctx.pop3_ssl = ssl_result.ssl;

    // recv buffer
    String8 recv_buf = {.str = arena_push(perm_arena, RECV_CAP + 1, true),
                        .size = 0};
    ctx.recv_buf = recv_buf;

    // check for server ready message
    Net_Result recv_res = recv_until_crlf_tls(ctx.pop3_ssl, &ctx.recv_buf);
    if (recv_res.status != Net_Status_Ok)
      goto cleanup;

    POP3_Result res = pop3_is_response_ok(ctx.recv_buf);
    if (res.ok == false && res.reply == POP3_Err) {
      printf("POP3 Server response error\n");
      goto cleanup;
    }
  }
  log_info(str8_lit("Server connection established.\n"));

  while (!WindowShouldClose()) {
    async_poll(ctx.async, 0);

    // Set mouse cursor back
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);

    // Run once per frame
    Clay_SetLayoutDimensions((Clay_Dimensions){.width = GetScreenWidth(),
                                               .height = GetScreenHeight()});

    Vector2 mousePosition = GetMousePosition();
    Vector2 scrollDelta = GetMouseWheelMoveV();

    // Enhance scroll sensitivity and smoothness
    float scrollMultiplier = 3.0f; // Increase scroll sensitivity
    scrollDelta.x *= scrollMultiplier;
    scrollDelta.y *= scrollMultiplier;

    Clay_SetPointerState((Clay_Vector2){mousePosition.x, mousePosition.y},
                         IsMouseButtonDown(0));
    Clay_UpdateScrollContainers(
        true, (Clay_Vector2){scrollDelta.x, scrollDelta.y}, GetFrameTime());

    Clay_RenderCommandArray renderCommands;

    Clay_BeginLayout();

    switch (ctx.gui_state) {
    case GUI_State_Login:
      gui_login(&ctx);
      break;
    case GUI_State_Menu:
      gui_menu(&ctx);
      break;
    }

    renderCommands = Clay_EndLayout(GetFrameTime());

    // text input handle
    Clay_ElementData username_data =
        Clay_GetElementData(CLAY_ID("username-input"));
    Clay_ElementData password_data =
        Clay_GetElementData(CLAY_ID("password-input"));

    Rectangle username_bounds = (Rectangle){
        username_data.boundingBox.x, username_data.boundingBox.y,
        username_data.boundingBox.width, username_data.boundingBox.height};
    Rectangle password_bounds = (Rectangle){
        password_data.boundingBox.x, password_data.boundingBox.y,
        password_data.boundingBox.width, password_data.boundingBox.height};

    text_input_update(&username_input, username_bounds);
    text_input_update(&password_input, password_bounds);

    BeginDrawing();
    ClearBackground(BLACK);
    Clay_Raylib_Render(renderCommands, &font);

    text_input_draw(&username_input, username_bounds);
    text_input_draw(&password_input, password_bounds);

    EndDrawing();
  }
  Clay_Raylib_Close();

cleanup:;
  LogScopeResult log = log_scope_end(perm_arena, LogMsgKind_All);
  append_data_to_file_path(ctx.conf.log_path, log.string);
  printf("log created!\n");
  StrEvalPrint(ctx.conf.log_path);
  StrEvalPrint(log.string);

  arena_release(perm_arena);
  return 0;
}

int main2(int argc, char* argv[]) {
  Arena* perm_arena = arena_alloc(MB(64), KB(64));
  log_active = log_alloc();
  log_scope_begin();
  Context ctx = {0};

  if (argc != 2) {
    fprintf(stderr, "Config file not provided\nusage: server <config file>\n");
    goto cleanup;
  }

  ctx.conf = config_from_file(perm_arena, str8_cstring(argv[1]));

  // initialization
  {
    // setup socket
    Net_Socket conn_result = net_connect(ctx.conf.addr, ctx.conf.pop3_port);
    if (conn_result.status != Net_Status_Ok) {
      goto cleanup;
    }
    ctx.pop3_fd = conn_result.fd;

    // connect tls
    Net_SSL ssl_result = tls_connect(ctx.pop3_fd);
    if (ssl_result.ok == false) {
      goto cleanup;
    }
    ctx.pop3_ssl = ssl_result.ssl;

    // recv buffer
    String8 recv_buf = {.str = arena_push(perm_arena, RECV_CAP + 1, true),
                        .size = 0};
    ctx.recv_buf = recv_buf;

    // check for server ready message
    Net_Result recv_res = recv_until_crlf_tls(ctx.pop3_ssl, &ctx.recv_buf);
    if (recv_res.status != Net_Status_Ok)
      goto cleanup;

    POP3_Result res = pop3_is_response_ok(ctx.recv_buf);
    if (res.ok == false && res.reply == POP3_Err) {
      printf("POP3 Server response error\n");
      goto cleanup;
    }
  }

  printf("Connected to server\n");

  ctx.current_state = CLI_State_Login;

  while (ctx.current_state != CLI_State_Quit) {
    switch (ctx.current_state) {
    case CLI_State_Login:
      cli_login(perm_arena, &ctx);
      break;
    case CLI_State_Menu:
      cli_menu(&ctx);
      break;
    case CLI_State_Inbox:
      cli_inbox(&ctx);
      break;
    case CLI_State_Compose:
      cli_compose(&ctx);
      break;
    case CLI_State_Refresh:
      cli_refresh(&ctx);
      break;
    case CLI_State_Quit:
    case CLI_State_COUNT:
      break;
    }
  }

  tls_close(ctx.pop3_ssl);
  close(ctx.pop3_fd);
  tls_cleanup();

cleanup:;
  LogScopeResult log = log_scope_end(perm_arena, LogMsgKind_All);
  append_data_to_file_path(ctx.conf.log_path, log.string);

  arena_release(perm_arena);
  return 0;
}

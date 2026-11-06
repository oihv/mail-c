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
#include "threadpool.h"

#include "third_party/raylib/src/raylib.h"
#define CLAY_IMPLEMENTATION
#pragma push_macro("fn") // temporarily undefine
#undef fn
#include "third_party/clay/clay.h"
#include "third_party/clay/clay_renderer_raylib.h"
#pragma pop_macro("fn")

#include "text_input.h"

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
#include "text_input.c"

// Error handling helper
void HandleClayErrors(Clay_ErrorData errorData) {
  printf("%s", errorData.errorText.chars);
}

const Clay_Color COLOR_LIGHT = (Clay_Color){224, 215, 210, 255};
const Clay_Color COLOR_RED = (Clay_Color){168, 66, 28, 255};
const Clay_Color COLOR_ORANGE = (Clay_Color){225, 138, 50, 255};

int main(void) {
  Clay_Raylib_Initialize(1024, 768, "EggChat",
                         FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI |
                             FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);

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

  // Enable debugger
  Clay_SetDebugModeEnabled(true);

  TextInput username_input = {0};

  while (!WindowShouldClose()) {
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

    // int textBoxFontSize = 24;
    //
    // Clay_Sizing layoutExpand = {.width = CLAY_SIZING_GROW(0),
    //                             .height = CLAY_SIZING_GROW(0)};
    //
    // Clay_Color contentBackgroundColor = {90, 90, 90, 255};
    // An example of laying out a UI with a fixed width sidebar and flexible
    // width main content
    CLAY(CLAY_ID("OuterContainer"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                     .padding = CLAY_PADDING_ALL(16),
                     .childGap = 16},
          .backgroundColor = {255, 250, 250, 255}}) {
      CLAY(CLAY_ID("SideBar"),
           {.layout = {.layoutDirection = CLAY_TOP_TO_BOTTOM,
                       .sizing = {.width = CLAY_SIZING_FIXED(300),
                                  .height = CLAY_SIZING_GROW(0)},
                       .padding = CLAY_PADDING_ALL(16),
                       .childGap = 16},
            .backgroundColor = COLOR_LIGHT}) {
        CLAY(CLAY_ID("ProfilePictureOuter"),
             {.layout = {.sizing = {.width = CLAY_SIZING_GROW(0)},
                         .padding = CLAY_PADDING_ALL(16),
                         .childGap = 16,
                         .childAlignment = {.y = CLAY_ALIGN_Y_CENTER}},
              .backgroundColor = COLOR_RED}) {
          CLAY(CLAY_ID("ProfilePicture"),
               {
                   .layout = {.sizing = {.width = CLAY_SIZING_FIXED(60),
                                         .height = CLAY_SIZING_FIXED(60)}},
               }) {}
          CLAY_TEXT(CLAY_STRING("Clay - UI Library"),
                    {.fontSize = 24, .textColor = {255, 255, 255, 255}});
        }

        // Standard C code like loops etc work inside components
        // for (int i = 0; i < 5; i++) { SidebarItemComponent(); }

        CLAY(CLAY_ID("MainContent"),
             {.layout = {.sizing = {.width = CLAY_SIZING_GROW(0),
                                    .height = CLAY_SIZING_GROW(0)}},
              .backgroundColor = COLOR_LIGHT}) {
          CLAY(CLAY_ID("recipient"),
               {.layout = {.sizing = {.width = CLAY_SIZING_GROW(),
                                      .height = CLAY_SIZING_FIXED(40)}},
                .backgroundColor = COLOR_RED}) {}
        }
      }
    }

    renderCommands = Clay_EndLayout(GetFrameTime());

    Clay_ElementData password_data = Clay_GetElementData(CLAY_ID("recipient"));

    if (password_data.found) {
      Rectangle bounds = {
          password_data.boundingBox.x, password_data.boundingBox.y,
          password_data.boundingBox.width, password_data.boundingBox.height};

      text_input_update(&username_input, bounds);
      text_input_draw(&username_input, bounds);
    }

    BeginDrawing();
    ClearBackground(BLACK);
    Clay_Raylib_Render(renderCommands, &font);
    EndDrawing();
  }
  Clay_Raylib_Close();
}
int main2(int argc, char* argv[]) {
  Arena* perm_arena = arena_alloc(MB(64), KB(64));
  log_active = log_alloc();
  log_scope_begin();
  CLI ctx = {0};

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

fn void gui_login(Context* ctx) {
  CLAY(
      CLAY_ID("OuterContainer"),
      {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                  .padding = CLAY_PADDING_ALL(16),
                  .childGap = 22,
                  .layoutDirection = CLAY_TOP_TO_BOTTOM,
                  .childAlignment = {CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER}},
       .backgroundColor = COLOR_NORD0}) {

    CLAY_TEXT(CLAY_STRING("mail-c"),
              {.fontSize = 48, .textColor = COLOR_NORD4});
    CLAY(CLAY_ID("username"),
         {.layout = {.sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                .height = CLAY_SIZING_FIXED(50)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("Username"),
                {.fontSize = 24, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("username-input"),
           {.layout = {.sizing = {.height = CLAY_SIZING_FIXED(40),
                                  .width = CLAY_SIZING_GROW()}},
            .backgroundColor = COLOR_NORD1}) {}
    }
    CLAY(CLAY_ID("password"),
         {.layout = {.sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                .height = CLAY_SIZING_FIXED(50)},
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("Password"),
                {.fontSize = 24, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("password-input"),
           {.layout = {.sizing = {.height = CLAY_SIZING_FIXED(40),
                                  .width = CLAY_SIZING_GROW()}},
            .backgroundColor = COLOR_NORD1}) {}
    }
    CLAY(CLAY_ID("gap"), {.layout =
                              {
                                  .sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                             .height = CLAY_SIZING_FIXED(40)},
                              },
                          .backgroundColor = {0, 0, 0, 0}}) {}
    CLAY(CLAY_ID("submit-button"),
         {.layout = {.sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                .height = CLAY_SIZING_FIXED(40)},
                     .childAlignment = {CLAY_ALIGN_X_CENTER,
                                        CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = Clay_Hovered() ? COLOR_NORD2 : COLOR_NORD3}) {
      CLAY_TEXT(CLAY_STRING("Submit"),
                {.fontSize = 24, .textColor = COLOR_NORD4});
      if (Clay_Hovered() && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        async_submit(ctx->async, act_auth_work, act_auth_complete, act_auth_free, ctx);
      }
    }
  }
  // notifications
  {
    u64 idx = 0;
    ForEachNode(notif, Notif, ctx->notif_list.first) {
      CLAY(CLAY_IDI("notifications", idx),
           {.layout = {.padding = {.left = 4, .right = 4}},
            .floating = {
                .attachTo = CLAY_ATTACH_TO_ROOT,
                .zIndex = 1,
                .attachPoints = {.element = CLAY_ATTACH_POINT_LEFT_BOTTOM,
                                 .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM}}}) {
        CLAY_TEXT(CLAY_STRING("floating"),
                  {.fontSize = 24, .textColor = COLOR_NORD4});
      }
    }
  }
}

fn void gui_menu(Context* ctx) {
  CLAY(
      CLAY_ID("OuterContainer"),
      {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                  .padding = CLAY_PADDING_ALL(16),
                  .childGap = 22,
                  .layoutDirection = CLAY_TOP_TO_BOTTOM,
                  .childAlignment = {CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER}},
       .backgroundColor = COLOR_NORD0}) {
    CLAY_TEXT(CLAY_STRING("menu"),
              {.fontSize = 48, .textColor = COLOR_NORD4});
  }
  // notifications
  {
    u64 idx = 0;
    ForEachNode(notif, Notif, ctx->notif_list.first) {
      CLAY(CLAY_IDI("notifications", idx),
           {.layout = {.padding = {.left = 4, .right = 4}},
            .floating = {
                .attachTo = CLAY_ATTACH_TO_ROOT,
                .zIndex = 1,
                .attachPoints = {.element = CLAY_ATTACH_POINT_LEFT_BOTTOM,
                                 .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM}}}) {
        CLAY_TEXT(string8_to_clay_string(notif->msg),
                  {.fontSize = 24, .textColor = COLOR_NORD4});
      }
    }
  }
}

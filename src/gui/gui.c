// ---------------------------------------------------------------------------
// Notifications
// ---------------------------------------------------------------------------

fn void notif_push(Context* ctx, String8 msg) {
  if (ctx->notif_list.node_count == 0) {
    arena_clear(ctx->notif_arena);
  }

  Notif* notif = arena_push(ctx->notif_arena, sizeof(Notif), 1);
  notif->msg = str8_copy(ctx->notif_arena, msg);
  notif->elapsed = 0.0f;
  notif->next = 0;

  SLLQueuePush(ctx->notif_list.first, ctx->notif_list.last, notif);
  ctx->notif_list.node_count += 1;
}

fn void notif_update(Context* ctx, f32 dt) {
  Notif** previous = &ctx->notif_list.first;
  Notif* notif = ctx->notif_list.first;
  Notif* last = 0;

  while (notif) {
    notif->elapsed += dt;

    if (notif->elapsed >= 6.0f) {
      *previous = notif->next;
      ctx->notif_list.node_count -= 1;
      notif = *previous;
    } else {
      previous = &notif->next;
      last = notif;
      notif = notif->next;
    }
  }

  ctx->notif_list.last = last;

  if (ctx->notif_list.first == 0) {
    arena_clear(ctx->notif_arena);
  }
}

fn void gui_notifications(Context* ctx) {
  u64 index = 0;

  ForEachNode(notif, Notif, ctx->notif_list.first) {
    CLAY(CLAY_IDI("notification", index),
         {.layout = {.padding = {.left = 10, .right = 10, .top = 6,
                                 .bottom = 6}},
          .backgroundColor = COLOR_NORD1,
          .cornerRadius = CLAY_CORNER_RADIUS(4),
          .floating = {
              .attachTo = CLAY_ATTACH_TO_ROOT,
              .zIndex = 10,
              .attachPoints = {.element = CLAY_ATTACH_POINT_LEFT_BOTTOM,
                               .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM},
              .offset = {.x = 16, .y = -(f32)(index * 42) - 16}}}) {
      CLAY_TEXT(string8_to_clay_string(notif->msg),
                {.fontSize = 16, .textColor = COLOR_NORD4});
    }

    index += 1;
  }
}

// ---------------------------------------------------------------------------
// Login
// ---------------------------------------------------------------------------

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
    CLAY_TEXT(CLAY_STRING("Sign in to your account"),
              {.fontSize = 18, .textColor = COLOR_NORD8});

    CLAY(CLAY_ID("username"),
         {.layout = {.sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                .height = CLAY_SIZING_FIXED(56)},
                     .childGap = 4,
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("Username"),
                {.fontSize = 18, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("username-input"),
           {.layout = {.sizing = {.height = CLAY_SIZING_FIXED(36),
                                  .width = CLAY_SIZING_GROW()}},
            .backgroundColor = COLOR_NORD1}) {}
    }

    CLAY(CLAY_ID("password"),
         {.layout = {.sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                .height = CLAY_SIZING_FIXED(56)},
                     .childGap = 4,
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("Password"),
                {.fontSize = 18, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("password-row"),
           {.layout = {.sizing = {.width = CLAY_SIZING_GROW(),
                                  .height = CLAY_SIZING_FIXED(36)},
                       .childGap = 6,
                       .layoutDirection = CLAY_LEFT_TO_RIGHT}}) {
        CLAY(CLAY_ID("password-input"),
             {.layout = {.sizing = {.width = CLAY_SIZING_GROW(),
                                    .height = CLAY_SIZING_GROW()}},
              .backgroundColor = COLOR_NORD1}) {}

        CLAY(CLAY_ID("password-visibility"),
             {.layout = {.sizing = {.width = CLAY_SIZING_FIXED(58),
                                    .height = CLAY_SIZING_GROW()},
                         .childAlignment = {CLAY_ALIGN_X_CENTER,
                                            CLAY_ALIGN_Y_CENTER}},
              .backgroundColor =
                  Clay_Hovered() ? COLOR_NORD2 : COLOR_NORD3,
              .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
          CLAY_TEXT(ctx->show_password ? CLAY_STRING("Hide")
                                       : CLAY_STRING("Show"),
                    {.fontSize = 14, .textColor = COLOR_NORD4});

          if (Clay_Hovered() &&
              IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            ctx->show_password = !ctx->show_password;
            text_input_set_mask(ctx->login_password_input,
                                !ctx->show_password);
          }
        }
      }
    }

    CLAY(CLAY_ID("submit-button"),
         {.layout = {.sizing = {.width = CLAY_SIZING_PERCENT(0.4),
                                .height = CLAY_SIZING_FIXED(42)},
                     .childAlignment = {CLAY_ALIGN_X_CENTER,
                                        CLAY_ALIGN_Y_CENTER}},
          .backgroundColor = ctx->pending_ops > 0
                                 ? COLOR_NORD3
                                 : (Clay_Hovered() ? COLOR_NORD2
                                                   : COLOR_NORD3)}) {
      CLAY_TEXT(ctx->pending_ops > 0 ? CLAY_STRING("Signing in...")
                                     : CLAY_STRING("Sign in"),
                {.fontSize = 20, .textColor = COLOR_NORD4});

      if (ctx->pending_ops == 0 && Clay_Hovered() &&
          IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        String8 username =
            str8_cstring((char*)text_input_get_text(ctx->login_username_input));
        String8 password =
            str8_cstring((char*)text_input_get_text(ctx->login_password_input));

        if (username.size == 0 || password.size == 0) {
          notif_push(ctx, str8_lit("Enter a username and password."));
        } else {
          if (str8_find(username, str8_lit("@")) == username.size &&
              ctx->conf.mail_domain.size > 0) {
            ctx->username =
                str8f(ctx->perm_arena, "%.*s@%.*s", str8_fmt(username),
                      str8_fmt(ctx->conf.mail_domain));
          } else {
            ctx->username = str8_copy(ctx->perm_arena, username);
          }
          ctx->password = str8_copy(ctx->perm_arena, password);

          act_auth_submit(ctx);
        }
      }
    }
  }

  gui_notifications(ctx);
}

// ---------------------------------------------------------------------------
// Inbox / menu
// ---------------------------------------------------------------------------

fn void gui_select_mail(Context* ctx, i64 index) {
  if (index < 0 || (u64)index >= ctx->mails.count) {
    ctx->selected_mail = -1;
    ctx->selected_body = (String8){0};
    return;
  }

  ctx->selected_mail = index;
  arena_clear(ctx->body_arena);
  ctx->selected_body =
      db_client_get_mail(ctx->body_arena, ctx->db, ctx->username,
                         ctx->mails.v[index].uid);

  // Clay only understands '\n'. Strip the '\r' halves of CRLF line endings.
  u64 write = 0;
  ForEachIndex(i, ctx->selected_body.size) {
    u8 c = ctx->selected_body.str[i];
    if (c != '\r') {
      ctx->selected_body.str[write++] = c;
    }
  }
  ctx->selected_body.size = write;
  if (ctx->selected_body.str) {
    ctx->selected_body.str[write] = 0;
  }
}

fn void gui_menu(Context* ctx) {
  CLAY(
      CLAY_ID("OuterContainer"),
      {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                  .childGap = 0,
                  .layoutDirection = CLAY_TOP_TO_BOTTOM},
       .backgroundColor = COLOR_NORD0}) {

    // Header -----------------------------------------------------------------
    CLAY(CLAY_ID("header"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(64)},
                     .padding = {.left = 16, .right = 16},
                     .childGap = 12,
                     .childAlignment = {CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER},
                     .layoutDirection = CLAY_LEFT_TO_RIGHT},
          .backgroundColor = COLOR_NORD3}) {
      CLAY_TEXT(CLAY_STRING("mail-c"),
                {.fontSize = 28, .textColor = COLOR_NORD4});

      CLAY(CLAY_ID("header-spacer"),
           {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                  CLAY_SIZING_FIXED(1)}}}) {}

      CLAY_TEXT(string8_to_clay_string(ctx->username),
                {.fontSize = 16, .textColor = COLOR_NORD4});

      CLAY_TEXT(string8_to_clay_string(str8_cstring(ctx->last_refresh_text)),
                {.fontSize = 14, .textColor = COLOR_NORD4});

      // Refresh
      CLAY(CLAY_ID("refresh-button"),
           {.layout = {.sizing = {CLAY_SIZING_FIXED(104),
                                  CLAY_SIZING_FIXED(38)},
                       .childAlignment = {CLAY_ALIGN_X_CENTER,
                                          CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = ctx->pending_ops > 0
                                   ? COLOR_NORD3
                                   : (Clay_Hovered() ? COLOR_NORD2
                                                     : COLOR_NORD3),
            .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
        CLAY_TEXT(ctx->pending_ops > 0 ? CLAY_STRING("Working...")
                                       : CLAY_STRING("Refresh"),
                  {.fontSize = 16, .textColor = COLOR_NORD4});
        if (ctx->pending_ops == 0 && Clay_Hovered() &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          act_refresh_submit(ctx);
        }
      }

      // Compose
      CLAY(CLAY_ID("compose-button"),
           {.layout = {.sizing = {CLAY_SIZING_FIXED(104),
                                  CLAY_SIZING_FIXED(38)},
                       .childAlignment = {CLAY_ALIGN_X_CENTER,
                                          CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = Clay_Hovered() ? COLOR_NORD2 : COLOR_NORD3,
            .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
        CLAY_TEXT(CLAY_STRING("Compose"),
                  {.fontSize = 16, .textColor = COLOR_NORD4});
        if (ctx->pending_ops == 0 && Clay_Hovered() &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          text_input_set_text(ctx->compose_to_input, "");
          text_input_set_text(ctx->compose_subject_input, "");
          text_input_set_text(ctx->compose_body_input, "");
          ctx->gui_state = GUI_State_Compose;
        }
      }

      // Delete
      b32 can_delete =
          ctx->pending_ops == 0 && ctx->selected_mail >= 0 &&
          (u64)ctx->selected_mail < ctx->mails.count;
      CLAY(CLAY_ID("delete-button"),
           {.layout = {.sizing = {CLAY_SIZING_FIXED(104),
                                  CLAY_SIZING_FIXED(38)},
                       .childAlignment = {CLAY_ALIGN_X_CENTER,
                                          CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = !can_delete
                                   ? COLOR_NORD1
                                   : (Clay_Hovered() ? COLOR_NORD11
                                                     : COLOR_NORD3),
            .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
        CLAY_TEXT(CLAY_STRING("Delete"),
                  {.fontSize = 16, .textColor = COLOR_NORD4});
        if (can_delete && Clay_Hovered() &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          act_delete_submit(ctx);
        }
      }
    }

    // Inbox split ------------------------------------------------------------
    CLAY(CLAY_ID("inbox"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                     .childGap = 1,
                     .layoutDirection = CLAY_LEFT_TO_RIGHT},
          .backgroundColor = COLOR_NORD2}) {

      // Message list
      CLAY(CLAY_ID("mail-list-scroll"),
           {.layout = {.sizing = {CLAY_SIZING_PERCENT(0.36f),
                                  CLAY_SIZING_GROW(0)},
                       .padding = CLAY_PADDING_ALL(8),
                       .childGap = 4,
                       .layoutDirection = CLAY_TOP_TO_BOTTOM},
            .backgroundColor = COLOR_NORD1,
            .clip = {.vertical = true,
                     .childOffset = Clay_GetScrollOffset()}}) {

        if (ctx->mails.count == 0) {
          CLAY_TEXT(CLAY_STRING("No messages"),
                    {.fontSize = 16, .textColor = COLOR_NORD8});
        }

        ForEachIndex(i, ctx->mails.count) {
          DB_MailSummary* mail = &ctx->mails.v[i];
          b32 selected = ctx->selected_mail == (i64)i;

          CLAY(CLAY_IDI("mail-item", i),
               {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                      CLAY_SIZING_FIXED(74)},
                           .padding = CLAY_PADDING_ALL(8),
                           .childGap = 2,
                           .layoutDirection = CLAY_TOP_TO_BOTTOM},
                .backgroundColor = selected
                                       ? COLOR_NORD2
                                       : (Clay_Hovered() ? COLOR_NORD3
                                                         : COLOR_NORD1),
                .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
            CLAY_TEXT(mail->sender.size
                          ? string8_to_clay_string(mail->sender)
                          : CLAY_STRING("(unknown sender)"),
                      {.fontSize = 16, .textColor = COLOR_NORD4});

            CLAY_TEXT(mail->subject.size
                          ? string8_to_clay_string(mail->subject)
                          : CLAY_STRING("(no subject)"),
                      {.fontSize = 14, .textColor = COLOR_NORD5});

            CLAY_TEXT(mail->date.size ? string8_to_clay_string(mail->date)
                                      : CLAY_STRING(""),
                      {.fontSize = 12, .textColor = COLOR_NORD5});

            if (Clay_Hovered() &&
                IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
              gui_select_mail(ctx, (i64)i);
            }
          }
        }
      }

      // Message view
      CLAY(CLAY_ID("mail-view-scroll"),
           {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                       .padding = CLAY_PADDING_ALL(16),
                       .childGap = 8,
                       .layoutDirection = CLAY_TOP_TO_BOTTOM},
            .backgroundColor = COLOR_NORD0,
            .clip = {.vertical = true,
                     .childOffset = Clay_GetScrollOffset()}}) {

        if (ctx->selected_mail < 0 ||
            (u64)ctx->selected_mail >= ctx->mails.count) {
          CLAY_TEXT(CLAY_STRING("Select a message to read it."),
                    {.fontSize = 18, .textColor = COLOR_NORD8});
        } else {
          DB_MailSummary* mail = &ctx->mails.v[ctx->selected_mail];

          CLAY_TEXT(mail->subject.size
                        ? string8_to_clay_string(mail->subject)
                        : CLAY_STRING("(no subject)"),
                    {.fontSize = 26, .textColor = COLOR_NORD4,
                     .wrapMode = CLAY_TEXT_WRAP_WORDS});

          CLAY_TEXT(mail->sender.size
                        ? string8_to_clay_string(mail->sender)
                        : CLAY_STRING("(unknown sender)"),
                    {.fontSize = 16, .textColor = COLOR_NORD8});

          CLAY_TEXT(mail->date.size ? string8_to_clay_string(mail->date)
                                    : CLAY_STRING(""),
                    {.fontSize = 14, .textColor = COLOR_NORD5});

          CLAY(CLAY_ID("mail-view-separator"),
               {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                      CLAY_SIZING_FIXED(1)}},
                .backgroundColor = COLOR_NORD2}) {}

          CLAY_TEXT(ctx->selected_body.size
                        ? string8_to_clay_string(ctx->selected_body)
                        : CLAY_STRING("(empty message)"),
                    {.fontSize = 16, .textColor = COLOR_NORD4,
                     .wrapMode = CLAY_TEXT_WRAP_NEWLINES});
        }
      }
    }
  }

  gui_notifications(ctx);
}

// ---------------------------------------------------------------------------
// Compose
// ---------------------------------------------------------------------------

fn void gui_compose(Context* ctx) {
  CLAY(
      CLAY_ID("OuterContainer"),
      {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                  .padding = CLAY_PADDING_ALL(16),
                  .childGap = 12,
                  .layoutDirection = CLAY_TOP_TO_BOTTOM},
       .backgroundColor = COLOR_NORD0}) {

    CLAY(CLAY_ID("compose-header"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(48)},
                     .childGap = 12,
                     .childAlignment = {CLAY_ALIGN_X_LEFT, CLAY_ALIGN_Y_CENTER},
                     .layoutDirection = CLAY_LEFT_TO_RIGHT}}) {
      CLAY_TEXT(CLAY_STRING("Compose"),
                {.fontSize = 30, .textColor = COLOR_NORD4});

      CLAY(CLAY_ID("compose-header-spacer"),
           {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                  CLAY_SIZING_FIXED(1)}}}) {}

      // Cancel
      CLAY(CLAY_ID("compose-cancel"),
           {.layout = {.sizing = {CLAY_SIZING_FIXED(104),
                                  CLAY_SIZING_FIXED(38)},
                       .childAlignment = {CLAY_ALIGN_X_CENTER,
                                          CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = Clay_Hovered() ? COLOR_NORD2 : COLOR_NORD3,
            .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
        CLAY_TEXT(CLAY_STRING("Cancel"),
                  {.fontSize = 16, .textColor = COLOR_NORD4});
        if (ctx->pending_ops == 0 && Clay_Hovered() &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          ctx->gui_state = GUI_State_Menu;
        }
      }

      // Send
      CLAY(CLAY_ID("compose-send"),
           {.layout = {.sizing = {CLAY_SIZING_FIXED(104),
                                  CLAY_SIZING_FIXED(38)},
                       .childAlignment = {CLAY_ALIGN_X_CENTER,
                                          CLAY_ALIGN_Y_CENTER}},
            .backgroundColor = ctx->pending_ops > 0
                                   ? COLOR_NORD3
                                   : (Clay_Hovered() ? COLOR_NORD8
                                                     : COLOR_NORD3),
            .cornerRadius = CLAY_CORNER_RADIUS(4)}) {
        CLAY_TEXT(ctx->pending_ops > 0 ? CLAY_STRING("Sending...")
                                       : CLAY_STRING("Send"),
                  {.fontSize = 16, .textColor = COLOR_NORD4});
        if (ctx->pending_ops == 0 && Clay_Hovered() &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          act_compose_submit(ctx);
        }
      }
    }

    CLAY(CLAY_ID("compose-to"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(52)},
                     .childGap = 4,
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("To"),
                {.fontSize = 16, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("compose-to-input"),
           {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                  CLAY_SIZING_FIXED(36)}},
            .backgroundColor = COLOR_NORD1}) {}
    }

    CLAY(CLAY_ID("compose-subject"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(52)},
                     .childGap = 4,
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("Subject"),
                {.fontSize = 16, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("compose-subject-input"),
           {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                  CLAY_SIZING_FIXED(36)}},
            .backgroundColor = COLOR_NORD1}) {}
    }

    CLAY(CLAY_ID("compose-body"),
         {.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)},
                     .childGap = 4,
                     .layoutDirection = CLAY_TOP_TO_BOTTOM}}) {
      CLAY_TEXT(CLAY_STRING("Message"),
                {.fontSize = 16, .textColor = COLOR_NORD4});
      CLAY(CLAY_ID("compose-body-input"),
           {.layout = {.sizing = {CLAY_SIZING_GROW(0),
                                  CLAY_SIZING_GROW(0)}},
            .backgroundColor = COLOR_NORD1}) {}
    }
  }

  gui_notifications(ctx);
}

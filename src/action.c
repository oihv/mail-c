// NOTE: depends on async.c as async_arena is used

fn void* act_auth_work(void* user_data) {
  Context* ctx = (Context*)user_data;
  async_temp = temp_begin(async_arena);
  AuthResult* out = arena_push(async_temp.arena, sizeof(AuthResult), 1);
  out->ok = true;

  Temp scratch = arena_scratch_get(0, 0);
  // username
  {
    POP3_Result res = pop3_send_and_response_ok_tls(
        ctx->pop3_ssl,
        str8f(scratch.arena, "USER %.*s%.*s", str8_fmt(ctx->username),
              str8_fmt(CRLF)),
        &ctx->recv_buf);
    if (!res.ok && res.reply == POP3_Err) {
      out->ok = false;
      goto end;
    }
  }
  // username
  {
    POP3_Result res = pop3_send_and_response_ok_tls(
        ctx->pop3_ssl,
        str8f(scratch.arena, "PASS %.*s%.*s", str8_fmt(ctx->username),
              str8_fmt(CRLF)),
        &ctx->recv_buf);
    if (!res.ok && res.reply == POP3_Err) {
      out->ok = false;
      goto end;
    }
  }

end:;
  arena_scratch_release(scratch);
  return out;
}

fn void act_auth_complete(void* result_ptr, void* user_data) {
  AuthResult* res = (AuthResult*)result_ptr;
  Context* ctx = (Context*)user_data;

  Notif* notif = arena_push(ctx->notif_arena, sizeof(Notif), 1);
  if (res->ok) {
    ctx->gui_state = GUI_State_Menu;
    notif->msg =
        str8_copy(ctx->notif_arena, str8_lit("Authentication succeeded.\n"));
  } else {
    ctx->gui_state = GUI_State_Login;
    notif->msg =
        str8_copy(ctx->notif_arena, str8_lit("Authentication failed, read log for more info.\n"));
  }
  SLLQueuePush(ctx->notif_list.first, ctx->notif_list.last, notif);

  printf("anjavn\n");
}

fn void act_auth_free(void* result_ptr) { temp_end(async_temp); }

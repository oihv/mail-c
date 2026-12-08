// Async actions. Everything in a *_work function runs on the worker thread;
// everything in a *_complete function runs on the UI thread.

// ---------------------------------------------------------------------------
// Notifications / small helpers
// ---------------------------------------------------------------------------

fn void act_notify(Context* ctx, String8 msg) { notif_push(ctx, msg); }

fn void act_set_last_refresh_text(Context* ctx, u64 epoch) {
  ctx->last_refresh_epoch = epoch;

  if (epoch == 0) {
    strcpy(ctx->last_refresh_text, "Last refresh: never");
    return;
  }

  time_t raw = (time_t)epoch;
  struct tm* info = localtime(&raw);
  char timestamp[64] = {0};
  strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", info);
  snprintf(ctx->last_refresh_text, sizeof(ctx->last_refresh_text),
           "Last refresh: %s", timestamp);
}

fn void act_op_finished(Context* ctx) {
  if (ctx->pending_ops > 0) {
    ctx->pending_ops -= 1;
  }
}

// ---------------------------------------------------------------------------
// POP3 connection management
// ---------------------------------------------------------------------------

fn b32 act_pop3_connect_raw(Context* ctx) {
  if (ctx->pop3_ssl) {
    return true;
  }

  Net_Socket conn = net_connect(ctx->conf.addr, ctx->conf.pop3_port);
  if (conn.status != Net_Status_Ok) {
    return false;
  }

  Net_SSL tls = tls_connect(conn.fd);
  if (!tls.ok) {
    if (tls.ssl) {
      SSL_free(tls.ssl);
    }
    close(conn.fd);
    return false;
  }

  // Server greeting.
  if (recv_until_crlf_tls(tls.ssl, &ctx->recv_buf).status != Net_Status_Ok) {
    tls_close(tls.ssl);
    close(conn.fd);
    return false;
  }

  POP3_Result greeting = pop3_is_response_ok(ctx->recv_buf);
  if (!greeting.ok || greeting.reply == POP3_Err) {
    tls_close(tls.ssl);
    close(conn.fd);
    return false;
  }

  ctx->pop3_fd = conn.fd;
  ctx->pop3_ssl = tls.ssl;
  ctx->pop3_authenticated = false;
  return true;
}

fn b32 act_pop3_authenticate(Context* ctx, Arena* arena) {
  POP3_Result res = pop3_send_and_response_ok_tls(
      ctx->pop3_ssl,
      str8f(arena, "USER %.*s%.*s", str8_fmt(ctx->username),
            str8_fmt(CRLF)),
      &ctx->recv_buf);
  if (!res.ok || res.reply != POP3_Ok) {
    return false;
  }

  res = pop3_send_and_response_ok_tls(
      ctx->pop3_ssl,
      str8f(arena, "PASS %.*s%.*s", str8_fmt(ctx->password),
            str8_fmt(CRLF)),
      &ctx->recv_buf);
  if (!res.ok || res.reply != POP3_Ok) {
    return false;
  }

  ctx->pop3_authenticated = true;
  return true;
}

fn b32 act_pop3_ensure_authenticated(Context* ctx, Arena* arena) {
  if (!act_pop3_connect_raw(ctx)) {
    return false;
  }
  if (ctx->pop3_authenticated) {
    return true;
  }
  if (act_pop3_authenticate(ctx, arena)) {
    return true;
  }

  // Leave a clean state so the next attempt creates a fresh connection.
  act_pop3_close(ctx);
  return false;
}

fn void act_pop3_close(Context* ctx) {
  if (ctx->pop3_ssl) {
    tls_close(ctx->pop3_ssl);
  }
  if (ctx->pop3_fd >= 0) {
    close(ctx->pop3_fd);
  }
  ctx->pop3_ssl = 0;
  ctx->pop3_fd = -1;
  ctx->pop3_authenticated = false;
}

// ---------------------------------------------------------------------------
// Message parsing helpers
// ---------------------------------------------------------------------------

fn String8 act_after_status_line(String8 reply) {
  u64 pos = str8_find(reply, CRLF);
  if (pos == reply.size) {
    return (String8){0};
  }
  return str8_substr(reply, r1u64(pos + CRLF.size, reply.size));
}

fn b32 act_starts_with_ci(String8 string, char* prefix) {
  u64 length = strlen(prefix);
  if (string.size < length) {
    return false;
  }

  ForEachIndex(i, length) {
    u8 a = string.str[i];
    u8 b = (u8)prefix[i];
    if (a >= 'A' && a <= 'Z') {
      a = (u8)(a - 'A' + 'a');
    }
    if (b >= 'A' && b <= 'Z') {
      b = (u8)(b - 'A' + 'a');
    }
    if (a != b) {
      return false;
    }
  }

  return true;
}

fn void act_parse_mail(Arena* arena, String8 mail, String8* sender,
                       String8* subject, String8* date, String8* body) {
  *sender = (String8){0};
  *subject = (String8){0};
  *date = (String8){0};
  *body = (String8){0};

  u64 separator = str8_find(mail, str8_lit("\r\n\r\n"));
  u64 separator_size = 4;
  String8 line_separator = CRLF;

  if (separator == mail.size) {
    separator = str8_find(mail, str8_lit("\n\n"));
    separator_size = 2;
    line_separator = str8_lit("\n");
  }

  String8 headers = mail;
  if (separator != mail.size) {
    headers = str8_substr(mail, r1u64(0, separator));
    *body = str8_substr(mail, r1u64(separator + separator_size, mail.size));
  }

  String8List lines = str8_split(arena, headers, line_separator);
  ForEachNode(line, String8Node, lines.first) {
    String8 value = line->string;

    if (act_starts_with_ci(value, "From:")) {
      *sender = str8_skip_chop_whitespace(
          str8_substr(value, r1u64(5, value.size)));
    } else if (act_starts_with_ci(value, "Subject:")) {
      *subject = str8_skip_chop_whitespace(
          str8_substr(value, r1u64(8, value.size)));
    } else if (act_starts_with_ci(value, "Date:")) {
      *date = str8_skip_chop_whitespace(
          str8_substr(value, r1u64(5, value.size)));
    }
  }
}

// Remove POP3 byte-stuffing (a leading '.' on a line is doubled by the server).
fn String8 act_pop3_unescape(Arena* arena, String8 mail) {
  String8List lines = str8_split(arena, mail, CRLF);
  String8List out = {0};

  ForEachNode(line, String8Node, lines.first) {
    String8 value = line->string;
    if (value.size > 0 && value.str[0] == '.') {
      value.str += 1;
      value.size -= 1;
    }
    str8_list_push(arena, &out, value);
  }

  return str8_list_join(arena, &out, &(StringJoin){.sep = CRLF});
}

typedef struct Act_Pop3Entry Act_Pop3Entry;
struct Act_Pop3Entry {
  u64 number;
  u64 octets;
  String8 uid;
  b32 has_uid;
};

typedef struct Act_Pop3EntryArray Act_Pop3EntryArray;
struct Act_Pop3EntryArray {
  Act_Pop3Entry* v;
  u64 count;
};

fn Act_Pop3EntryArray act_parse_list(Arena* arena, String8 reply) {
  Act_Pop3EntryArray result = {0};

  String8 body = act_after_status_line(reply);
  String8List lines = str8_split(arena, body, CRLF);

  u64 count = 0;
  ForEachNode(line, String8Node, lines.first) {
    if (line->string.size == 0 ||
        str8_compare_cstring(line->string, ".")) {
      continue;
    }

    String8List parts = str8_split(arena, line->string, str8_lit(" "));
    if (parts.node_count >= 2) {
      count += 1;
    }
  }

  if (count == 0) {
    return result;
  }

  result.v = arena_push(arena, sizeof(Act_Pop3Entry) * count, 1);
  ForEachNode(line, String8Node, lines.first) {
    if (line->string.size == 0 ||
        str8_compare_cstring(line->string, ".")) {
      continue;
    }

    String8List parts = str8_split(arena, line->string, str8_lit(" "));
    if (parts.node_count < 2) {
      continue;
    }

    Act_Pop3Entry* entry = &result.v[result.count++];
    entry->number = str8_to_u64(parts.first->string);
    entry->octets = str8_to_u64(parts.first->next->string);
  }

  return result;
}

fn void act_parse_uidl(Arena* arena, String8 reply, Act_Pop3EntryArray* entries) {
  String8 body = act_after_status_line(reply);
  String8List lines = str8_split(arena, body, CRLF);

  ForEachNode(line, String8Node, lines.first) {
    if (line->string.size == 0 ||
        str8_compare_cstring(line->string, ".")) {
      continue;
    }

    String8List parts = str8_split(arena, line->string, str8_lit(" "));
    if (parts.node_count < 2) {
      continue;
    }

    u64 number = str8_to_u64(parts.first->string);

    ForEachIndex(i, entries->count) {
      if (entries->v[i].number == number) {
        // The UIDL reply lives in ctx->recv_buf and is overwritten by RETR, so
        // copy it into the scratch arena immediately.
        entries->v[i].uid = str8_copy(arena, parts.first->next->string);
        entries->v[i].has_uid = true;
        break;
      }
    }
  }
}

// ---------------------------------------------------------------------------
// Auth
// ---------------------------------------------------------------------------

fn void* act_auth_work(void* user_data) {
  Context* ctx = (Context*)user_data;
  AuthResult* out = arena_push(async_result_arena(), sizeof(AuthResult), 1);
  out->ok = false;

  Temp scratch = arena_scratch_get(0, 0);
  out->ok = act_pop3_ensure_authenticated(ctx, scratch.arena);
  arena_scratch_release(scratch);

  return out;
}

fn void act_auth_complete(void* result_ptr, void* user_data) {
  AuthResult* result = (AuthResult*)result_ptr;
  Context* ctx = (Context*)user_data;

  act_op_finished(ctx);

  if (result->ok) {
    ctx->gui_state = GUI_State_Menu;
    ctx->selected_mail = -1;
    act_set_last_refresh_text(
        ctx, db_client_get_last_refresh(ctx->db, ctx->username));
    act_notify(ctx, str8_lit("Authentication succeeded."));
    act_refresh_submit(ctx);
  } else {
    ctx->gui_state = GUI_State_Login;
    act_notify(ctx,
               str8_lit("Authentication failed. Check the log for details."));
  }
}

// ---------------------------------------------------------------------------
// Refresh (LIST + UIDL + RETR all missing messages)
// ---------------------------------------------------------------------------

fn void* act_refresh_work(void* user_data) {
  Context* ctx = (Context*)user_data;
  Arena* result_arena = async_result_arena();
  RefreshResult* out = arena_push(result_arena, sizeof(RefreshResult), 1);
  out->ok = false;
  out->fetched = 0;

  Temp scratch = arena_scratch_get(0, 0);

  if (!act_pop3_ensure_authenticated(ctx, scratch.arena)) {
    out->error =
        str8_copy(result_arena, str8_lit("Could not connect to the POP3 server."));
    goto end;
  }

  // LIST gives us message numbers and sizes.
  POP3_Result res = pop3_send_and_multiline_ok_tls(
      ctx->pop3_ssl, str8f(scratch.arena, "LIST%.*s", str8_fmt(CRLF)),
      &ctx->recv_buf);
  if (!res.ok || res.reply != POP3_Ok) {
    out->error =
        str8_copy(result_arena, str8_lit("The POP3 server rejected LIST."));
    goto end;
  }

  Act_Pop3EntryArray entries = act_parse_list(scratch.arena, ctx->recv_buf);

  // UIDL is optional. When available it lets us avoid re-downloading messages
  // and keeps the cache stable across sessions.
  b32 uids_available = false;
  res = pop3_send_and_multiline_ok_tls(
      ctx->pop3_ssl, str8f(scratch.arena, "UIDL%.*s", str8_fmt(CRLF)),
      &ctx->recv_buf);

  if (res.ok && res.reply == POP3_Ok) {
    act_parse_uidl(scratch.arena, ctx->recv_buf, &entries);

    uids_available = true;
    ForEachIndex(i, entries.count) {
      if (!entries.v[i].has_uid) {
        uids_available = false;
        break;
      }
    }
  }

  if (!uids_available) {
    // Message numbers change when mail is deleted, so number-based caching is
    // only safe if every refresh starts from a clean slate.
    ForEachIndex(i, entries.count) {
      entries.v[i].uid = (String8){0};
      entries.v[i].has_uid = false;
    }
    db_client_clear_account(ctx->db, ctx->username);
  }

  db_client_mark_all_stale(ctx->db, ctx->username);

  ForEachIndex(i, entries.count) {
    Act_Pop3Entry* entry = &entries.v[i];
    String8 uid = entry->has_uid
                      ? entry->uid
                      : str8f(scratch.arena, "%lu", entry->number);

    if (entry->has_uid &&
        db_client_has_mail(ctx->db, ctx->username, uid)) {
      db_client_touch_mail(ctx->db, ctx->username, uid, entry->number,
                           entry->octets);
      continue;
    }

    res = pop3_send_and_multiline_ok_tls(
        ctx->pop3_ssl,
        str8f(scratch.arena, "RETR %lu%.*s", entry->number,
              str8_fmt(CRLF)),
        &ctx->recv_buf);
    if (!res.ok || res.reply != POP3_Ok) {
      out->error = str8f(result_arena,
                         "Failed to retrieve message %lu from the server.",
                         entry->number);
      goto end;
    }

    String8 raw = act_after_status_line(ctx->recv_buf);

    // The terminating ".\r\n" is not part of the message.
    if (raw.size >= 3) {
      raw.size -= 3;
    }

    String8 mail = act_pop3_unescape(scratch.arena, raw);

    String8 sender = {0};
    String8 subject = {0};
    String8 date = {0};
    String8 body = {0};
    act_parse_mail(scratch.arena, mail, &sender, &subject, &date, &body);

    db_client_store_mail(ctx->db, ctx->username, uid, entry->number, sender,
                         subject, date, entry->octets, mail, body);
    out->fetched += 1;
  }

  db_client_delete_stale(ctx->db, ctx->username);

  out->mails =
      db_client_get_mail_summaries(result_arena, ctx->db, ctx->username);
  out->last_refresh_epoch = (u64)time(NULL);
  db_client_set_last_refresh(ctx->db, ctx->username, out->last_refresh_epoch);
  out->ok = true;

end:
  if (!out->ok) {
    act_pop3_close(ctx);
  }
  arena_scratch_release(scratch);
  return out;
}

fn void act_refresh_complete(void* result_ptr, void* user_data) {
  RefreshResult* result = (RefreshResult*)result_ptr;
  Context* ctx = (Context*)user_data;

  act_op_finished(ctx);

  if (!result->ok) {
    act_notify(ctx, result->error.size ? result->error
                                       : str8_lit("Refresh failed."));
    return;
  }

  // Preserve the selected message across the refresh, if it still exists.
  Temp scratch = arena_scratch_get(0, 0);
  String8 keep_uid = {0};
  if (ctx->selected_mail >= 0 &&
      (u64)ctx->selected_mail < ctx->mails.count) {
    keep_uid = str8_copy(
        scratch.arena, ctx->mails.v[ctx->selected_mail].uid);
  }

  arena_clear(ctx->mail_arena);
  ctx->mails.count = result->mails.count;

  if (result->mails.count > 0) {
    ctx->mails.v = arena_push(
        ctx->mail_arena, sizeof(DB_MailSummary) * result->mails.count, 1);

    ForEachIndex(i, result->mails.count) {
      DB_MailSummary* dst = &ctx->mails.v[i];
      DB_MailSummary* src = &result->mails.v[i];
      dst->message_number = src->message_number;
      dst->octets = src->octets;
      dst->uid = str8_copy(ctx->mail_arena, src->uid);
      dst->sender = str8_copy(ctx->mail_arena, src->sender);
      dst->subject = str8_copy(ctx->mail_arena, src->subject);
      dst->date = str8_copy(ctx->mail_arena, src->date);
    }
  } else {
    ctx->mails.v = 0;
  }

  ctx->selected_mail = -1;
  if (keep_uid.size > 0) {
    ForEachIndex(i, ctx->mails.count) {
      if (str8_compare(ctx->mails.v[i].uid, keep_uid)) {
        ctx->selected_mail = (i64)i;
        break;
      }
    }
  }

  arena_clear(ctx->body_arena);
  ctx->selected_body = (String8){0};
  if (ctx->selected_mail >= 0) {
    String8 uid = ctx->mails.v[ctx->selected_mail].uid;
    ctx->selected_body =
        db_client_get_mail(ctx->body_arena, ctx->db, ctx->username, uid);
  }

  act_set_last_refresh_text(ctx, result->last_refresh_epoch);

  if (result->fetched > 0) {
    act_notify(ctx, str8f(scratch.arena, "Inbox refreshed: %u new message%s.",
                          result->fetched, result->fetched == 1 ? "" : "s"));
  } else {
    act_notify(ctx, str8_lit("Inbox is up to date."));
  }

  arena_scratch_release(scratch);
}

// ---------------------------------------------------------------------------
// Compose / send
// ---------------------------------------------------------------------------

fn String8List act_split_recipients(Arena* arena, String8 value) {
  String8List result = {0};
  u64 start = 0;

  ForEachIndex(i, value.size + 1) {
    b32 at_end = i == value.size;
    b32 is_separator =
        !at_end && (value.str[i] == ',' || value.str[i] == ';' ||
                    value.str[i] == '\n' || value.str[i] == '\r');

    if (at_end || is_separator) {
      String8 part =
          str8_skip_chop_whitespace(str8_substr(value, r1u64(start, i)));
      if (part.size > 0) {
        str8_list_push(arena, &result, part);
      }
      start = i + 1;
    }
  }

  return result;
}

fn b32 act_smtp_recv(SSL* ssl, String8* buf, SMTP_ReplyCode expected) {
  if (recv_smtp_reply_tls(ssl, buf).status != Net_Status_Ok) {
    return false;
  }
  return smtp_get_reply_code(*buf) == expected;
}

fn b32 act_smtp_recv_class(SSL* ssl, String8* buf, i32 expected_class) {
  if (recv_smtp_reply_tls(ssl, buf).status != Net_Status_Ok) {
    return false;
  }
  return smtp_get_reply_code(*buf) / 100 == expected_class;
}

fn void* act_compose_work(void* user_data) {
  Context* ctx = (Context*)user_data;
  Arena* result_arena = async_result_arena();
  ComposeResult* out = arena_push(result_arena, sizeof(ComposeResult), 1);
  out->ok = false;

  Temp scratch = arena_scratch_get(0, 0);

  String8List recipients =
      act_split_recipients(scratch.arena, ctx->compose_to);
  if (recipients.node_count == 0) {
    out->error =
        str8_copy(result_arena, str8_lit("Enter at least one recipient."));
    goto end;
  }

  String8 recipients_joined =
      str8_list_join(scratch.arena, &recipients,
                     &(StringJoin){.sep = str8_lit(", ")});

  String8 message = imf_message_compose_ex(
      scratch.arena, imf_local_date(scratch.arena), ctx->username,
      recipients_joined, ctx->compose_subject, ctx->compose_body);

  Net_Socket conn = net_connect(ctx->conf.addr, ctx->conf.smtp_port);
  if (conn.status != Net_Status_Ok) {
    out->error =
        str8_copy(result_arena, str8_lit("Could not connect to the SMTP server."));
    goto end;
  }

  Net_SSL tls = tls_connect(conn.fd);
  if (!tls.ok) {
    if (tls.ssl) {
      SSL_free(tls.ssl);
    }
    close(conn.fd);
    out->error =
        str8_copy(result_arena, str8_lit("Could not start TLS with the SMTP server."));
    goto end;
  }

  b32 good = false;

  if (!act_smtp_recv(tls.ssl, &ctx->recv_buf, RC_SERVICE_READY)) {
    goto smtp_done;
  }

  if (send_all_tls(tls.ssl, smtp_command_ehlo(scratch.arena, ctx->conf.addr))
          .status != Net_Status_Ok ||
      !act_smtp_recv_class(tls.ssl, &ctx->recv_buf, 2)) {
    goto smtp_done;
  }

  if (send_all_tls(
          tls.ssl,
          smtp_command_auth_plain(scratch.arena, ctx->username, ctx->password))
          .status != Net_Status_Ok ||
      !act_smtp_recv(tls.ssl, &ctx->recv_buf, RC_AUTH_SUCCESS)) {
    goto smtp_done;
  }

  if (send_all_tls(tls.ssl, smtp_command_from(scratch.arena, ctx->username))
          .status != Net_Status_Ok ||
      !act_smtp_recv_class(tls.ssl, &ctx->recv_buf, 2)) {
    goto smtp_done;
  }

  ForEachNode(recipient, String8Node, recipients.first) {
    if (send_all_tls(tls.ssl,
                     smtp_command_to(scratch.arena, recipient->string))
            .status != Net_Status_Ok ||
        !act_smtp_recv_class(tls.ssl, &ctx->recv_buf, 2)) {
      goto smtp_done;
    }
  }

  if (send_all_tls(tls.ssl, smtp_command_data(scratch.arena)).status !=
          Net_Status_Ok ||
      !act_smtp_recv(tls.ssl, &ctx->recv_buf, RC_START_MAIL_INPUT)) {
    goto smtp_done;
  }

  if (send_all_tls(tls.ssl, message).status != Net_Status_Ok ||
      !act_smtp_recv_class(tls.ssl, &ctx->recv_buf, 2)) {
    goto smtp_done;
  }

  // Best effort QUIT; delivery already succeeded at this point.
  send_all_tls(tls.ssl, smtp_command_quit(scratch.arena));
  recv_smtp_reply_tls(tls.ssl, &ctx->recv_buf);

  good = true;

smtp_done:
  tls_close(tls.ssl);
  close(conn.fd);

  out->ok = good;
  if (!good) {
    out->error = str8_copy(
        result_arena,
        str8_lit("SMTP rejected the message. Check the log for details."));
  }

end:
  arena_scratch_release(scratch);
  return out;
}

fn void act_compose_complete(void* result_ptr, void* user_data) {
  ComposeResult* result = (ComposeResult*)result_ptr;
  Context* ctx = (Context*)user_data;

  act_op_finished(ctx);

  if (!result->ok) {
    act_notify(ctx, result->error.size ? result->error
                                       : str8_lit("Sending failed."));
    return;
  }

  act_notify(ctx, str8_lit("Message sent."));

  text_input_set_text(ctx->compose_to_input, "");
  text_input_set_text(ctx->compose_subject_input, "");
  text_input_set_text(ctx->compose_body_input, "");
  ctx->gui_state = GUI_State_Menu;

  act_refresh_submit(ctx);
}

// ---------------------------------------------------------------------------
// Delete
// ---------------------------------------------------------------------------

fn void* act_delete_work(void* user_data) {
  Context* ctx = (Context*)user_data;
  Arena* result_arena = async_result_arena();
  DeleteResult* out = arena_push(result_arena, sizeof(DeleteResult), 1);
  out->ok = false;

  Temp scratch = arena_scratch_get(0, 0);

  if (!act_pop3_ensure_authenticated(ctx, scratch.arena)) {
    out->error =
        str8_copy(result_arena, str8_lit("Could not connect to the POP3 server."));
    goto end;
  }

  POP3_Result res = pop3_send_and_response_ok_tls(
      ctx->pop3_ssl,
      str8f(scratch.arena, "DELE %lu%.*s", ctx->delete_number,
            str8_fmt(CRLF)),
      &ctx->recv_buf);
  if (!res.ok || res.reply != POP3_Ok) {
    out->error = str8_copy(
        result_arena, str8_lit("The server rejected the delete request."));
    goto end;
  }

  // DELE is only committed on QUIT, so close the session. The next refresh
  // reconnects and re-authenticates.
  pop3_send_and_response_ok_tls(
      ctx->pop3_ssl, str8f(scratch.arena, "QUIT%.*s", str8_fmt(CRLF)),
      &ctx->recv_buf);
  act_pop3_close(ctx);

  db_client_delete_mail(ctx->db, ctx->username, ctx->delete_uid);
  out->ok = true;

end:
  if (!out->ok) {
    act_pop3_close(ctx);
  }
  arena_scratch_release(scratch);
  return out;
}

fn void act_delete_complete(void* result_ptr, void* user_data) {
  DeleteResult* result = (DeleteResult*)result_ptr;
  Context* ctx = (Context*)user_data;

  act_op_finished(ctx);

  if (!result->ok) {
    act_notify(ctx, result->error.size ? result->error
                                       : str8_lit("Delete failed."));
    return;
  }

  ctx->selected_mail = -1;
  arena_clear(ctx->body_arena);
  ctx->selected_body = (String8){0};

  act_notify(ctx, str8_lit("Message deleted."));
  act_refresh_submit(ctx);
}

// ---------------------------------------------------------------------------
// Submission helpers (UI thread)
// ---------------------------------------------------------------------------

fn b32 act_submit_common(Context* ctx, AsyncWorkFn work_fn,
                         AsyncCompleteFn complete_fn) {
  if (ctx->pending_ops > 0) {
    return false;
  }

  if (!async_submit(ctx->async, work_fn, complete_fn, 0, ctx)) {
    return false;
  }

  ctx->pending_ops += 1;
  return true;
}

fn b32 act_auth_submit(Context* ctx) {
  if (ctx->username.size == 0 || ctx->password.size == 0) {
    act_notify(ctx, str8_lit("Enter a username and password."));
    return false;
  }
  return act_submit_common(ctx, act_auth_work, act_auth_complete);
}

fn b32 act_refresh_submit(Context* ctx) {
  return act_submit_common(ctx, act_refresh_work, act_refresh_complete);
}

fn b32 act_compose_submit(Context* ctx) {
  if (ctx->pending_ops > 0) {
    return false;
  }

  const char* to = text_input_get_text(ctx->compose_to_input);
  const char* subject = text_input_get_text(ctx->compose_subject_input);
  const char* body = text_input_get_text(ctx->compose_body_input);

  if (to == 0 || to[0] == '\0') {
    act_notify(ctx, str8_lit("Enter at least one recipient."));
    return false;
  }

  arena_clear(ctx->compose_arena);
  ctx->compose_to =
      str8_copy(ctx->compose_arena, str8_cstring((char*)to));
  ctx->compose_subject =
      str8_copy(ctx->compose_arena, str8_cstring((char*)subject));
  ctx->compose_body =
      str8_copy(ctx->compose_arena, str8_cstring((char*)body));

  return act_submit_common(ctx, act_compose_work, act_compose_complete);
}

fn b32 act_delete_submit(Context* ctx) {
  if (ctx->pending_ops > 0) {
    return false;
  }

  if (ctx->selected_mail < 0 ||
      (u64)ctx->selected_mail >= ctx->mails.count) {
    act_notify(ctx, str8_lit("Select a message first."));
    return false;
  }

  DB_MailSummary* mail = &ctx->mails.v[ctx->selected_mail];
  ctx->delete_uid = str8_copy(ctx->perm_arena, mail->uid);
  ctx->delete_number = mail->message_number;

  return act_submit_common(ctx, act_delete_work, act_delete_complete);
}

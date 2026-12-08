extern String8 CRLF;

fn String8 imf_local_date(Arena* arena) {
  time_t rawtime = time(NULL);
  struct tm* ti; // time info
  ti = localtime(&rawtime);

  char buf[256] = {};
  strftime(buf, 256, "%a, %e %b %G %T %z", ti);

  String8 res = str8_cstring(buf);
  String8 res_owned = str8_copy(arena, res);
  return res_owned;
}

// Converts arbitrary line endings to CRLF and byte-stuffs lines that start
// with '.' (SMTP transparency). The result is terminated by ".\r\n".
fn String8 imf_data_payload(Arena* arena, String8 data) {
  Temp scratch = arena_scratch_get(&arena, 1);
  String8List lines = {0};

  // Ignore trailing line endings so a body ending in '\n' doesn't produce an
  // extra blank line before the terminator.
  while (data.size > 0 &&
         (data.str[data.size - 1] == '\n' || data.str[data.size - 1] == '\r')) {
    data.size -= 1;
  }

  if (data.size == 0) {
    arena_scratch_release(scratch);
    return str8_copy(arena, str8_lit(".\r\n"));
  }

  u64 line_start = 0;
  ForEachIndex(i, data.size + 1) {
    if (i == data.size || data.str[i] == '\n') {
      String8 line = str8_substr(data, r1u64(line_start, i));
      if (line.size > 0 && line.str[line.size - 1] == '\r') {
        line.size -= 1;
      }

      if (line.size > 0 && line.str[0] == '.') {
        str8_list_pushf(scratch.arena, &lines, ".%.*s", str8_fmt(line));
      } else {
        str8_list_push(scratch.arena, &lines, line);
      }
      line_start = i + 1;
    }
  }

  StringJoin join = {.sep = CRLF, .post = str8_lit("\r\n.\r\n")};
  String8 res = str8_list_join(arena, &lines, &join);
  arena_scratch_release(scratch);
  return res;
}

fn String8 imf_message_compose_ex(Arena* arena, String8 date, String8 sender,
                                  String8 recipients, String8 subject,
                                  String8 data) {
  Temp scratch = arena_scratch_get(&arena, 1);
  String8List list = {0};
  String8 date_head =
      str8f(scratch.arena, "Date: %.*s%.*s", str8_fmt(date), str8_fmt(CRLF));
  str8_list_push(scratch.arena, &list, date_head);
  String8 from_head =
      str8f(scratch.arena, "From: %.*s%.*s", str8_fmt(sender), str8_fmt(CRLF));
  str8_list_push(scratch.arena, &list, from_head);
  String8 to_head =
      str8f(scratch.arena, "To: %.*s%.*s", str8_fmt(recipients), str8_fmt(CRLF));
  str8_list_push(scratch.arena, &list, to_head);
  if (subject.size > 0) {
    String8 subject_head = str8f(scratch.arena, "Subject: %.*s%.*s",
                                 str8_fmt(subject), str8_fmt(CRLF));
    str8_list_push(scratch.arena, &list, subject_head);
  }
  str8_list_push(scratch.arena, &list, CRLF); // blank crlf

  String8 body = imf_data_payload(arena, data);
  str8_list_push(scratch.arena, &list, body);

  String8 res = str8_list_join(arena, &list, 0);
  arena_scratch_release(scratch);
  return res;
}

fn String8 imf_message_compose(Arena* arena, String8 date, String8 sender,
                               String8 recipients, String8 data) {
  return imf_message_compose_ex(arena, date, sender, recipients, (String8){0},
                                data);
}

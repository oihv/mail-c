#ifndef CLIENT_H
#define CLIENT_H

typedef struct Context Context;
struct Context {
  CLI_State current_state;
  GUI_State gui_state;

  Config conf;

  Arena* perm_arena; // long-lived allocations (config strings, user details)
  sqlite3* db;       // client-side mail cache

  int pop3_fd;
  SSL* pop3_ssl;
  b32 pop3_authenticated;
  String8 recv_buf;

  String8 username;
  String8 password;

  Async* async; // async handle
  u32 pending_ops; // number of async actions currently queued/running

  NotifList notif_list;
  Arena* notif_arena; // store all notif structs and its strings, freed when notif is empty

  // Text fields are owned by main() and referenced here so the GUI can update
  // and draw them after the Clay layout has run.
  TextInput* login_username_input;
  TextInput* login_password_input;
  b32 show_password; // false by default: password is masked
  TextInput* compose_to_input;
  TextInput* compose_subject_input;
  TextInput* compose_body_input;

  // Inbox data. `mails` is rebuilt after every successful refresh; the body of
  // the selected message lives in `body_arena`.
  Arena* mail_arena;
  Arena* body_arena;
  DB_MailSummaryArray mails;
  i64 selected_mail;
  String8 selected_body;

  // Delete request (copied so the worker does not read the UI lists).
  String8 delete_uid;
  u64 delete_number;

  // Compose request (copied so editing does not race with the worker).
  Arena* compose_arena;
  String8 compose_to;
  String8 compose_subject;
  String8 compose_body;

  u64 last_refresh_epoch;
  char last_refresh_text[96];
};

#endif // CLIENT_H

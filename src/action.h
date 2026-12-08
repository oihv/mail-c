#ifndef ACTION_H
#define ACTION_H

typedef struct {
  b32 ok;
} AuthResult;

typedef struct {
  b32 ok;
  String8 error;
  DB_MailSummaryArray mails;
  u64 last_refresh_epoch;
  u32 fetched;
} RefreshResult;

typedef struct {
  b32 ok;
  String8 error;
} ComposeResult;

typedef struct {
  b32 ok;
  String8 error;
} DeleteResult;

fn void* act_auth_work(void* user_data);
fn void act_auth_complete(void* result_ptr, void* user_data);
fn void act_auth_free(void* result_ptr);

fn void* act_refresh_work(void* user_data);
fn void act_refresh_complete(void* result_ptr, void* user_data);

fn void* act_compose_work(void* user_data);
fn void act_compose_complete(void* result_ptr, void* user_data);

fn void* act_delete_work(void* user_data);
fn void act_delete_complete(void* result_ptr, void* user_data);

// UI-thread helpers. Return false when another operation is already running.
fn b32 act_auth_submit(Context* ctx);
fn b32 act_refresh_submit(Context* ctx);
fn b32 act_compose_submit(Context* ctx);
fn b32 act_delete_submit(Context* ctx);
fn void act_pop3_close(Context* ctx);

#endif // ACTION_H

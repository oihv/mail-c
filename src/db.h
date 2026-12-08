#ifndef DB_H
#define DB_H

#include <sqlite3.h>

// ----- client mail cache ---------------------------------------------------
// The GUI uses these functions. Mails are cached per account so the inbox can
// be displayed without touching the network.

typedef struct DB_MailSummary DB_MailSummary;
struct DB_MailSummary {
  u64 message_number;
  String8 uid;
  String8 sender;
  String8 subject;
  String8 date;
  u64 octets;
};

typedef struct DB_MailSummaryArray DB_MailSummaryArray;
struct DB_MailSummaryArray {
  DB_MailSummary* v;
  u64 count;
};

void db_client_mark_all_stale(sqlite3* db, String8 account);
void db_client_delete_stale(sqlite3* db, String8 account);
void db_client_clear_account(sqlite3* db, String8 account);
b32 db_client_has_mail(sqlite3* db, String8 account, String8 uid);
void db_client_touch_mail(sqlite3* db, String8 account, String8 uid,
                          u64 message_number, u64 octets);
void db_client_store_mail(sqlite3* db, String8 account, String8 uid,
                          u64 message_number, String8 sender,
                          String8 subject, String8 date, u64 octets,
                          String8 mail, String8 body);
void db_client_delete_mail(sqlite3* db, String8 account, String8 uid);
String8 db_client_get_mail(Arena* arena, sqlite3* db, String8 account,
                           String8 uid);
DB_MailSummaryArray db_client_get_mail_summaries(Arena* arena, sqlite3* db,
                                                 String8 account);
void db_client_set_last_refresh(sqlite3* db, String8 account, u64 timestamp);
u64 db_client_get_last_refresh(sqlite3* db, String8 account);

// ----- server-side storage (deprecated server) -----------------------------
sqlite3* db_open(String8 path);
i32 db_get_username_id(sqlite3* db, String8 username);
String8 db_get_password_for_username(Arena* arena, sqlite3* db,
                                     String8 username);
b32 db_check_username_registered(sqlite3* db, String8 username);
void db_store_mail(sqlite3* db, String8 sender, String8List* recipients,
                   String8 data);
String8 db_get_mail(Arena* arena, sqlite3* db, u64 mail_id);
u64 db_get_mails_count(sqlite3* db, String8 recipient);
u64 db_get_mails_total_octets(sqlite3* db, String8 recipient);
i64Array db_get_array_mail_octets(Arena* arena, sqlite3* db, String8 recipient);
i64Array db_get_array_mail_ids(Arena* arena, sqlite3* db, String8 recipient);

#endif

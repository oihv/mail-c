#ifndef IMF_H
#define IMF_H

#include <time.h>

fn String8 imf_local_date(Arena* arena);
fn String8 imf_message_compose(Arena* arena, String8 date, String8 from,
                               String8 recipients, String8 data);
// Composes a full DATA payload (including the terminating ".\r\n"), with an
// optional subject. `data` may use either LF or CRLF line endings; lines that
// start with '.' are byte-stuffed for SMTP.
fn String8 imf_message_compose_ex(Arena* arena, String8 date, String8 from,
                                  String8 recipients, String8 subject,
                                  String8 data);

#endif // IMF_H

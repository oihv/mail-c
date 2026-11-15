#ifndef ACTION_H
#define ACTION_H

typedef struct {
  b32 ok;
} AuthResult;

fn void* act_auth_work(void* user_data);
fn void act_auth_complete(void* result_ptr, void* user_data);
fn void act_auth_free(void* result_ptr);

#endif // ACTION_H

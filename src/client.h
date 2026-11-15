#ifndef CLIENT_H
#define CLIENT_H

typedef struct Context Context;
struct Context {
  CLI_State current_state;
  GUI_State gui_state;

  Config conf;

  int pop3_fd;
  SSL* pop3_ssl;
  String8 recv_buf;

  String8 username;
  String8 password;

  Async* async; // async handle

  NotifList notif_list;
  Arena* notif_arena; // store all notif structs and its strings, freed when notif is empty
};

#endif // CLIENT_H

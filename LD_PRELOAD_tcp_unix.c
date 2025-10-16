#define _GNU_SOURCE
#include <dlfcn.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define PRELOAD(sym_t, sym)                                  \
  static sym_t (*_##sym)();                                  \
  __attribute__((constructor)) static void _##sym##_init() { \
    _##sym = dlsym(RTLD_NEXT, #sym);                         \
  }                                                          \
  sym_t(sym)

#define ABSTRACT_SOCKET_NAME "/tmp/.TCP4-unix/"

#define WANT_REPLACE_SOCKET (addr->sa_family == AF_INET)

#define REPLACE_SOCKET                                             \
  struct sockaddr_in *in_addr = (struct sockaddr_in *)addr;        \
  struct sockaddr_un un_addr = {.sun_family = AF_UNIX};            \
  snprintf(un_addr.sun_path + 1, sizeof un_addr.sun_path - 1,      \
           ABSTRACT_SOCKET_NAME "%d", ntohs(in_addr->sin_port));   \
  socklen_t un_addr_len = offsetof(struct sockaddr_un, sun_path) + \
                          strlen(un_addr.sun_path + 1) + 1;        \
  int unix_sock = socket(AF_UNIX, SOCK_STREAM, 0);                 \
  dup2(unix_sock, sockfd);                                         \
  close(unix_sock);

PRELOAD(int, bind)(int sockfd, const struct sockaddr *addr, socklen_t addrlen) {
  if (!WANT_REPLACE_SOCKET) return _bind(sockfd, addr, addrlen);
  REPLACE_SOCKET;
  return bind(sockfd, (struct sockaddr *)&un_addr, un_addr_len);
}

PRELOAD(int, connect)(int sockfd, const struct sockaddr *addr,
                      socklen_t addrlen) {
  if (!WANT_REPLACE_SOCKET) return _connect(sockfd, addr, addrlen);
  REPLACE_SOCKET;
  return connect(sockfd, (struct sockaddr *)&un_addr, un_addr_len);
}

PRELOAD(int, accept)(int sockfd, struct sockaddr *_Nullable restrict addr,
                     socklen_t *_Nullable restrict addrlen) {
  struct sockaddr_storage addr_storage = {};
  struct sockaddr_un *un_addr = (struct sockaddr_un *)&addr_storage;
  getsockname(sockfd, (struct sockaddr *)&addr_storage,
              &(socklen_t){sizeof addr_storage});

  if (addr_storage.ss_family != AF_UNIX || un_addr->sun_path[0] != '\0' ||
      strncmp(un_addr->sun_path + 1, ABSTRACT_SOCKET_NAME,
              sizeof ABSTRACT_SOCKET_NAME - 1) != 0) {
    return _accept(sockfd, addr, addrlen);
  }

  int ret = _accept(sockfd, addr, addrlen);
  struct sockaddr_in *in_addr = (struct sockaddr_in *)addr;
  in_addr->sin_family = AF_INET;
  in_addr->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  in_addr->sin_port = 0;
  return ret;
}

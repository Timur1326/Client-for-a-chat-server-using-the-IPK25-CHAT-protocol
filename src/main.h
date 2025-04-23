#ifndef MAIN_H
#define MAIN_H

#include <stdbool.h>


// тип user_t должен быть объявлен до использования
typedef struct {
    char *login;
    char *disp_name;
    char *password;
    char *channel;
} user_t;

#define MAX_LINE 512

extern int global_sockfd;
extern user_t *global_user_ptr;
extern bool help_flag;
extern bool is_authenticated;

typedef struct {
    char *server_ip;      
    int server_port;      
    char *protocol;  
    uint16_t udp_timeout;
    uint8_t udp_max_numb;     
} arg_t;

typedef enum {
    STATE_START,
    STATE_AUTH,
    STATE_JOIN,
    STATE_OPEN,
    STATE_BYE
} fsm_state_t;

// функции
void handler();
void print_server_error(const char *buffer);
void print_help(void);
void user_help(void);
void user_free(user_t *user);
void fsm_chat(int sockfd , int is_udp, struct sockaddr_in *udp_addr, arg_t arguments);
void parse_arg(int argc, char *argv[], arg_t *arguments);
char *resolve_host(const char *host);


extern int global_sockfd;
extern user_t *global_user_ptr;
extern bool help_flag;
extern bool is_authenticated;
extern int is_udp_mode;
extern struct sockaddr_in udp_global_addr;

#endif
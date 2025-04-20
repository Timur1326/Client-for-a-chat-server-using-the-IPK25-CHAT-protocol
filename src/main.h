// main.h
#ifndef MAIN_H
#define MAIN_H


// This structure holds the command line arguments
typedef struct {
    char *server_ip;      
    int server_port;      
    char *protocol;       
} arg_t;

// Machine states for the finite state machine
typedef enum {
    STATE_START,
    STATE_AUTH,
    STATE_JOIN,
    STATE_OPEN,
    STATE_BYE
} fsm_state_t;

// This structure holds user information
typedef struct {
    char *login;
    char *disp_name;
    char *password;
    char *channel;
} user_t;



void handle();
void print_server_error(const char *buffer);
void read_line(const char *prompt, char *buffer, size_t size);
void send_line(int sockfd, const char *line);
int receive_response(int sockfd, char *buffer, size_t size);
void print_help(void);
void user_help(void);
void user_free(user_t *user);
void convert_input(char *input, user_t *user);
fsm_state_t tcp_start_state(int sockfd, char *input, char *buffer);
fsm_state_t tcp_auth_state(int sockfd, char *input, char *buffer, user_t user);
fsm_state_t tcp_open_state(int sockfd, char *input, char *buffer, user_t user);
fsm_state_t tcp_join_state(char *buffer);
void fsm_chat(int sockfd);
void parse_arg(int argc, char *argv[], arg_t *arguments);
void send_tcp(arg_t arguments);
char *resolve_host(const char *host);



#endif
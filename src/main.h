// main.h
#ifndef MAIN_H
#define MAIN_H


typedef struct {
    char *server_ip;      
    int server_port;      
    char *protocol;       
} arg_t;


typedef enum {
    STATE_START,
    STATE_AUTH,
    STATE_JOIN,
    STATE_OPEN,
    STATE_BYE
} fsm_state_t;



#endif